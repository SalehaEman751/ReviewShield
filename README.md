# ReviewShield

**Detecting Coordinated Fake-Review Campaigns**

A C++17 Data Structures and Algorithms semester project. ReviewShield looks at reviewer behaviour and relationships (not review text) to find groups of reviewers who may be coordinating to inflate or deflate a business's rating. Current version: **v1.1** (tabbed GUI with charts and node graphs).

> A flagged group is a **suspicious pattern, not proof of fraud**.

![Overview tab](docs/screenshots/gui_real.png)

## What it does

Given reviews (reviewer, business, rating, timestamp), ReviewShield:

1. Builds a bipartite graph of reviewers and businesses.
2. Finds reviewers who repeatedly review the same businesses (Jaccard similarity).
3. Groups them into candidate groups (DSU / BFS).
4. Checks rating similarity and posting-time closeness within each group (sliding window).
5. Gives each group a suspicion score, ranks the groups, and explains why each was flagged.
6. Shows the results in a tabbed C++ GUI with charts and node graphs.

## Data structures and algorithms

| Data structure / algorithm | Purpose |
|---|---|
| `unordered_map` | Fast ID lookup, string-to-integer mapping |
| Adjacency lists (sets) | Bipartite reviewer–business graph |
| Jaccard similarity | Overlap between two reviewers' business sets |
| Sliding window | Reviews posted close together in time |
| BFS | Explore connected reviewer groups |
| DSU (disjoint set union) | Connected components |
| Sorting / min-heap | Rank groups, keep top-k |

## Suspicion score

Five components, each in [0, 1], weighted and scaled to 0–100:

| Component | Value | Weight |
|---|---|---|
| Timing | per shared business, the share of members who posted inside the densest window (default 24 h), averaged | 0.35 |
| Rating | per shared business, 1 − (std dev of the members' stars) / 2, averaged | 0.20 |
| Overlap | average Jaccard between members | 0.15 |
| Shared businesses | 2 → 0, 6 or more → 1, linear | 0.15 |
| Group size | pair → 0, 8 or more → 1, linear | 0.15 |

Timing gets the largest weight because co-reviewing the same businesses and giving similar stars both happen naturally, while posting together is the least likely by chance. The weights are initial values chosen from these principles, not fitted to data. Defaults: minJaccard 0.7, window 24 h, flag threshold 60. Every group gets a plain-language reason.

## Dataset

- **Real data:** `data/reviewshield_clean.csv`, a subset of the [Yelp Open Dataset](https://business.yelp.com/data/resources/open-dataset/): 200 businesses, 15,595 reviewers, 18,640 reviews (2005-06-27 to 2022-01-19). Repeat reviews of the same business by the same user were removed (latest kept).
- **Synthetic data:** `data/synthetic_rings.csv`, planted coordinated groups produced by `tools/ring_generator.cpp`, with ground truth in `data/ground_truth.csv`. Synthetic data is always kept separate from real data and labelled as synthetic.

CSV columns: `review_id, user_id, business_id, stars, review_date` (`YYYY-MM-DD HH:MM:SS`).

The raw Yelp JSON files and the SQLite database are **not** in this repository.

## Results (summary)

Precision and recall are measured against **planted synthetic rings only**; the real data has no fraud labels.

- **Synthetic only** (seed 42, 8 rings): precision 1.000, recall 1.000. Ring scores 78.0 to 89.1.
- **Real only:** 301 candidate groups, highest score 52.5, so no real group is flagged at threshold 60.
- **Real + planted rings** (combined in memory): precision 1.000, recall 1.000 at threshold 60.
- **Robustness** (10 seeds × 7 harder ring settings): precision stays 1.000; recall drops to 0.875 when ring members spread their reviews over a week, and to 0.950 for rings of 2–3 members on only 2 businesses.

The planted rings are easy by construction (tight timing, identical business sets), so these numbers show the pipeline works as designed, not how it would do against real campaigns.

**Limitations**
- The Yelp Open Dataset has no fraud labels, so no real review is claimed to be fake.
- Candidate-group members in the real data almost never post close together, so timing detection is evaluated mainly on synthetic rings.
- Natural co-reviewing does not imply coordination.
- The weights and threshold are chosen from principles, not fitted.

## Repository structure

```
ReviewShield/
├── data/        reviewshield_clean.csv, synthetic_rings.csv, ground_truth.csv, exported candidate groups
├── docs/        screenshots/ (one per GUI tab)
├── include/     headers (Review, CandidateGroup, Scoring, AnalysisModel, ChartData, GuiCharts, ...)
├── src/         C++ source (loader, graph, similarity, grouping, signals, scoring, evaluation, GUI)
├── tests/       test programs and small test CSVs
├── third_party/ Dear ImGui 1.90.1 (unmodified, MIT licence), used by the GUI
├── tools/       ring_generator.cpp, evaluation_sweep.sh
├── .gitignore
└── README.md
```

## Build and run

All commands run from the project root in **Git Bash** on Windows. You need a C++17 compiler (MSYS2 UCRT g++). Tests print `All tests passed.`

**Why `-static`:** with MSYS2 UCRT g++ 14.2 from Git Bash, linking without `-static` failed with `ld returned 116`. With `-static` everything builds and the `.exe` files no longer need the MinGW runtime DLLs on the PATH. It also works with g++ on Linux.

To keep the lines short, set this once in your Git Bash window:

```bash
mkdir -p build
L="src/scoring.cpp src/group_signals.cpp src/candidate_groups.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp src/csv_loader.cpp"
```

### GUI (Dear ImGui + GLFW + OpenGL 3)

Dear ImGui is included in `third_party/imgui/`, so only GLFW has to be installed. One-time setup: open the **MSYS2 UCRT64** terminal (not Git Bash) and run:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-glfw
```

Then build (about 15 to 30 s) and run from Git Bash:

```bash
g++ -std=c++17 -static -Wall -Wextra -Iinclude -Ithird_party/imgui src/gui_main.cpp src/gui_charts.cpp src/chart_data.cpp src/analysis_model.cpp $L third_party/imgui/imgui.cpp third_party/imgui/imgui_draw.cpp third_party/imgui/imgui_tables.cpp third_party/imgui/imgui_widgets.cpp third_party/imgui/backends/imgui_impl_glfw.cpp third_party/imgui/backends/imgui_impl_opengl3.cpp -o build/reviewshield_gui.exe -lglfw3 -lopengl32 -lgdi32
./build/reviewshield_gui.exe
```

It opens `data/reviewshield_clean.csv` first; an optional argument opens another review CSV. On Linux, use `-lglfw -lGL` instead of `-lglfw3 -lopengl32 -lgdi32` and leave out `-static`.

Real and synthetic data are loaded separately and labelled on screen. Sliders set the window, minJaccard and top k. The results are split into five tabs:

| Tab | What it shows |
|---|---|
| **Overview** | Six summary tiles; pie charts of groups by score band, by size, and with or without a timing burst; the score histogram |
| **Ranked groups** | The ranked table with score, timing and rating bars. Double-click a row (or press Enter) to open it |
| **Group details** | One group, with Previous / Next and five sub-tabs: **Score** (gauge, pie of where the points come from, reason), **Timeline** (each member's reviews per shared business, densest window shaded), **Ratings** (stars bar chart, each member's stars and dates), **Network** (node graphs, below), **Reviewers** |
| **Compare groups** | The top 15 groups as stacked bars of their score components (click one to open it), and a pie of what drives the top groups |
| **How scoring works** | Pie of the score weights and what each component measures |

The **Network** sub-tab has two node graphs:
- **Reviewer network:** each member is a node on a circle. A solid wine line joins two reviewers who share 2 or more businesses with Jaccard at or above the slider value (thicker means higher). Weaker links are dashed grey. A table of every pair sits beside it.
- **Reviewers and businesses:** reviewers on the left, the businesses they reviewed on the right. A rose line means that review falls inside the burst window.

Hover any chart, node or line for exact numbers. Theme: wine and cream (#531B24, #6A2931, #C6B7A2, #E7D8C3, #F3ECE2) with a few muted extra hues for the chart series. Charts are drawn with Dear ImGui's own draw list, so no extra library is needed. The GUI's logic lives in `AnalysisModel` and `ChartData`, which have no GUI code and are tested without a window. Font: Segoe UI on Windows, DejaVu Sans on Linux, with Dear ImGui's built-in font as a fallback.

| | |
|---|---|
| ![Ranked groups](docs/screenshots/gui_ranked.png) | ![Group details](docs/screenshots/gui_details.png) |
| ![Reviewer network](docs/screenshots/gui_network.png) | ![Reviewers and businesses](docs/screenshots/gui_bipartite.png) |
| ![Ratings](docs/screenshots/gui_ratings.png) | ![Compare groups](docs/screenshots/gui_compare.png) |

### Tests

```bash
g++ -std=c++17 -static -Wall -Wextra -Iinclude tests/test_csv_loader.cpp src/csv_loader.cpp -o build/test_csv_loader.exe
g++ -std=c++17 -static -Wall -Wextra -Iinclude tests/test_bipartite_graph.cpp src/bipartite_graph.cpp -o build/test_bipartite_graph.exe
g++ -std=c++17 -static -Wall -Wextra -Iinclude tests/test_jaccard_edges.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp -o build/test_jaccard_edges.exe
g++ -std=c++17 -static -Wall -Wextra -Iinclude tests/test_candidate_groups.cpp src/candidate_groups.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp -o build/test_candidate_groups.exe
g++ -std=c++17 -static -Wall -Wextra -Iinclude tests/test_group_signals.cpp src/group_signals.cpp src/candidate_groups.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp -o build/test_group_signals.exe
g++ -std=c++17 -static -Wall -Wextra -Iinclude tests/test_scoring.cpp src/scoring.cpp -o build/test_scoring.exe
g++ -std=c++17 -static -Wall -Wextra -Iinclude tests/test_evaluation.cpp src/evaluation.cpp -o build/test_evaluation.exe
g++ -std=c++17 -static -Wall -Wextra -Iinclude tests/test_analysis_model.cpp src/analysis_model.cpp $L -o build/test_analysis_model.exe
g++ -std=c++17 -static -Wall -Wextra -Iinclude tests/test_chart_data.cpp src/chart_data.cpp src/analysis_model.cpp $L -o build/test_chart_data.exe
g++ -std=c++17 -static -Wall -Wextra -Iinclude tests/test_edge_cases.cpp src/analysis_model.cpp src/evaluation.cpp $L -o build/test_edge_cases.exe
for t in build/test_*.exe; do echo "$t"; ./"$t"; done
```

`test_edge_cases` covers the whole pipeline: empty and malformed files, CRLF and BOM, cliques, duplicates, boundary settings and ties.

### Synthetic ring generator

```bash
g++ -std=c++17 -static -O2 tools/ring_generator.cpp -o build/ring_generator.exe
./build/ring_generator.exe --seed 42
```

Reads the cleaned dataset and writes `data/synthetic_rings.csv` and `data/ground_truth.csv`. The same seed always gives the same rings.

### Command-line tools

Real and synthetic data are always separate runs.

```bash
# Candidate groups export (optional third argument: minJaccard, default 0.7)
g++ -std=c++17 -static -Wall -Wextra -Iinclude src/export_groups_main.cpp src/candidate_groups.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp src/csv_loader.cpp -o build/export_groups.exe
./build/export_groups.exe data/reviewshield_clean.csv data/candidate_groups_real
./build/export_groups.exe data/synthetic_rings.csv data/candidate_groups_synthetic

# Timing and rating signal summary (optional: window hours, minJaccard)
g++ -std=c++17 -static -Wall -Wextra -Iinclude src/signals_stats_main.cpp src/group_signals.cpp src/candidate_groups.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp src/csv_loader.cpp -o build/signals_stats.exe
./build/signals_stats.exe data/reviewshield_clean.csv 24

# Ranked groups (optional: top k, window hours, minJaccard)
g++ -std=c++17 -static -Wall -Wextra -Iinclude src/rank_groups_main.cpp $L -o build/rank_groups.exe
./build/rank_groups.exe data/reviewshield_clean.csv 10
./build/rank_groups.exe data/synthetic_rings.csv 10
```

`src/threshold_sweep_main.cpp` reproduces the evidence for the 0.7 minJaccard default.

### Evaluation and benchmark

Only the evaluation code reads `data/ground_truth.csv`. Results are labelled synthetic only, real only, or real plus planted rings (combined in memory; the files stay separate).

```bash
g++ -std=c++17 -static -Wall -Wextra -Iinclude src/evaluate_main.cpp src/evaluation.cpp $L -o build/evaluate.exe
g++ -std=c++17 -static -O2 -Wall -Wextra -Iinclude src/benchmark_main.cpp $L -o build/benchmark.exe
./build/evaluate.exe synthetic data/synthetic_rings.csv data/ground_truth.csv
./build/evaluate.exe real data/reviewshield_clean.csv
./build/evaluate.exe planted data/reviewshield_clean.csv data/synthetic_rings.csv data/ground_truth.csv
./build/benchmark.exe data/reviewshield_clean.csv 11
```

Robustness over 10 generator seeds and harder ring settings (needs `build/ring_generator.exe` and `build/evaluate.exe`; writes only to `build/eval/`):

```bash
bash tools/evaluation_sweep.sh
```

## Project status

| Step | Status |
|---|---|
| Dataset extraction and duplicate cleaning | Done |
| Synthetic ring generator | Done |
| CSV loader, bipartite graph | Done |
| Jaccard, edges, DSU / BFS, candidate groups | Done (default minJaccard 0.7) |
| Sliding window, scoring, ranking | Done (24 h window, min-heap top-k) |
| Evaluation (precision, recall, false positives, timing) | Done (synthetic and real reported separately) |
| Edge-case tests | Done |
| GUI | Done: five tabs, pie and bar charts, timeline, node graphs, wine and cream theme |
| Releases | `v0.1-engine`, `v1.0`, `v1.1` (tabbed GUI with charts) |

## Team and work split

| Person | Responsibility |
|---|---|
| Saleha Eman | First half: repo setup, ring generator, CSV loader, graph, Jaccard, DSU / BFS, candidate groups |
| Warisha Irshad | Second half: sliding window, scoring and ranking, evaluation, GUI, testing, documentation |

## Git workflow

- `main` always builds and works. Nobody commits directly to it.
- One branch per task: `feature/<task>` (for example `feature/csv-loader`).
- Every branch is merged through a pull request reviewed by the other team member.
- Small commits with clear messages.
- Milestone tags: `v0.1-engine` (first half handed over), `v1.0` (final demo), `v1.1` (tabbed GUI with charts).

## References

- Yelp Open Dataset: https://business.yelp.com/data/resources/open-dataset/
- Mukherjee, Liu, Glance. *Spotting Fake Reviewer Groups in Consumer Reviews.* WWW 2012.
- Rayana, Akoglu. *Collective Opinion Spam Detection: Bridging Review Networks and Metadata.* KDD 2015.
- Hussain et al. *Spammer group detection and diversification of customers' reviews.* PeerJ Computer Science, 2021.

## License and data use

Academic project. The dataset is derived from the Yelp Open Dataset and is used under its educational and academic terms. Do not redistribute the data outside the course.
