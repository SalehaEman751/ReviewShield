# ReviewShield

**Detecting Coordinated Fake-Review Campaigns**

A C++ Data Structures and Algorithms semester project. ReviewShield analyses reviewer behaviour and relationships (not review text) to find groups of reviewers who may be coordinating to inflate or deflate a business's rating.

> A flagged group is a **suspicious pattern, not proof of fraud**.

## What it does

Given reviews (reviewer, business, rating, timestamp), ReviewShield:

1. Builds a bipartite graph of reviewers and businesses.
2. Finds reviewers who repeatedly review the same businesses (Jaccard similarity).
3. Groups them into candidate groups (DSU / BFS).
4. Checks rating similarity and posting-time closeness within each group (sliding window).
5. Gives each group a suspicion score, ranks the groups, and explains why each was flagged.
6. Shows the results in a C++ GUI.

## Data structures and algorithms

| Data structure / algorithm | Purpose |
|---|---|
| `unordered_map` | Fast ID lookup, string-to-integer mapping |
| Adjacency lists (sets) | Bipartite reviewer–business graph |
| Jaccard similarity | Overlap between two reviewers' business sets |
| Sliding window | Reviews posted close together in time |
| BFS | Explore connected reviewer groups (DFS is optional and not implemented) |
| DSU (disjoint set union) | Connected components |
| Sorting / min-heap | Rank groups, keep top-k |

## Dataset

- **Real data:** `data/reviewshield_clean.csv`, a subset of the [Yelp Open Dataset](https://business.yelp.com/data/resources/open-dataset/): 200 businesses, 15,595 reviewers, 18,640 reviews (2005-06-27 to 2022-01-19). Repeat reviews of the same business by the same user were removed (latest kept).
- **Synthetic data:** `data/synthetic_rings.csv`, planted coordinated groups produced by `tools/ring_generator.cpp`, with ground truth in `data/ground_truth.csv`. Synthetic data is always kept separate from real data and labelled as synthetic.

CSV columns: `review_id, user_id, business_id, stars, review_date` (`YYYY-MM-DD HH:MM:SS`).

**Limitations**
- The Yelp Open Dataset has no fraud labels, so no real review is claimed to be fake.
- Same-day reviews of the same business are common in the real data (489 business-days with more than one review, across 171 of the 200 businesses), but candidate-group members almost never post close together (7 of 301 groups at a 24 h window, on one business each). Timing detection is therefore evaluated mainly on synthetic rings.
- Natural co-reviewing does not imply coordination.
- Detection quality (precision, recall) is measured against synthetic rings only.

The raw Yelp JSON files and the SQLite database are **not** in this repository.

## Repository structure

```
ReviewShield/
├── data/        reviewshield_clean.csv, synthetic_rings.csv, ground_truth.csv
├── tools/       ring_generator.cpp
├── src/         C++ source (loader, graph, similarity, grouping, scoring, GUI)
├── third_party/ Dear ImGui 1.90.1 (unmodified, MIT licence), used by the GUI
├── include/     shared headers (Review, CandidateGroup, SuspiciousGroup)
├── tests/       test programs and small test CSVs
├── docs/        project context document, design notes, report drafts
├── .gitignore
└── README.md
```

## Build and run

ReviewShield is being developed in C++17. The project currently includes a synthetic ring generator for creating test data.

### Prerequisites
- A C++ compiler supporting C++17 (e.g., GCC / MinGW).
- A terminal opened in the project root directory.

**Why `-static`:** every build line below links statically. With MSYS2 UCRT g++ 14.2 run from Git Bash on Windows, linking without `-static` failed with `ld returned 116`; with `-static` all programs build and give the same results as on Linux. `-static` also works with g++ on Linux. It makes the `.exe` files larger but they no longer need the MinGW runtime DLLs on the PATH.

**Shells:** the run lines use `.\build\name.exe` (PowerShell or cmd). In Git Bash, write `./build/name.exe` instead.

### Build the synthetic ring generator

```bash
g++ -std=c++17 -static -O2 tools/ring_generator.cpp -o build/ring_generator.exe
```

### Run the generator

```bash
.\build\ring_generator.exe --seed 42
```

The generator reads the cleaned review dataset and produces:

- `data/synthetic_rings.csv` — review data containing the generated synthetic rings.
- `data/ground_truth.csv` — ground-truth labels for evaluating detection results.

The seed can be changed to generate a different set of synthetic rings while keeping results reproducible for the same seed.

**Note:** The first-half engine (loader, graph, Jaccard edges, candidate groups, export) is complete. Timing and rating signals, scoring, the ranked command-line output, the evaluation programs and the GUI (ranked table and detail view) are in place.

### Build and run the first-half engine

Run from the project root. Tests print `All tests passed.`

```bash
g++ -std=c++17 -static -Wall -Wextra -Iinclude tests/test_csv_loader.cpp src/csv_loader.cpp -o build/test_csv_loader.exe
g++ -std=c++17 -static -Wall -Wextra -Iinclude tests/test_bipartite_graph.cpp src/bipartite_graph.cpp -o build/test_bipartite_graph.exe
g++ -std=c++17 -static -Wall -Wextra -Iinclude tests/test_jaccard_edges.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp -o build/test_jaccard_edges.exe
g++ -std=c++17 -static -Wall -Wextra -Iinclude tests/test_candidate_groups.cpp src/candidate_groups.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp -o build/test_candidate_groups.exe
```

### Build and run the timing, rating and scoring stage

Tests (print `All tests passed.`):

```bash
g++ -std=c++17 -static -Wall -Wextra -Iinclude tests/test_group_signals.cpp src/group_signals.cpp src/candidate_groups.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp -o build/test_group_signals.exe
g++ -std=c++17 -static -Wall -Wextra -Iinclude tests/test_scoring.cpp src/scoring.cpp -o build/test_scoring.exe
```

Signal summary and ranked command-line output (real and synthetic are always separate runs). `signals_stats` takes optional window hours (default 24) and minJaccard; `rank_groups` takes optional top k (default 10), window hours and minJaccard:

```bash
g++ -std=c++17 -static -Wall -Wextra -Iinclude src/signals_stats_main.cpp src/group_signals.cpp src/candidate_groups.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp src/csv_loader.cpp -o build/signals_stats.exe
g++ -std=c++17 -static -Wall -Wextra -Iinclude src/rank_groups_main.cpp src/scoring.cpp src/group_signals.cpp src/candidate_groups.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp src/csv_loader.cpp -o build/rank_groups.exe
.\build\signals_stats.exe data/reviewshield_clean.csv 24
.\build\rank_groups.exe data/reviewshield_clean.csv 10
.\build\rank_groups.exe data/synthetic_rings.csv 10
```

Design, formula and measured results: `docs/design_note_signals.md`. A ranked group is a suspicious pattern, not proof of fraud.

### Evaluation (Phase 5)

Only the evaluation code reads `data/ground_truth.csv`. Results are always labelled: synthetic only, real only, or real plus planted synthetic rings (combined in memory; the files stay separate). Default flag threshold: score 60.

```bash
g++ -std=c++17 -static -Wall -Wextra -Iinclude tests/test_evaluation.cpp src/evaluation.cpp -o build/test_evaluation.exe
g++ -std=c++17 -static -Wall -Wextra -Iinclude src/evaluate_main.cpp src/evaluation.cpp src/scoring.cpp src/group_signals.cpp src/candidate_groups.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp src/csv_loader.cpp -o build/evaluate.exe
g++ -std=c++17 -static -O2 -Wall -Wextra -Iinclude src/benchmark_main.cpp src/scoring.cpp src/group_signals.cpp src/candidate_groups.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp src/csv_loader.cpp -o build/benchmark.exe
.\build\evaluate.exe synthetic data/synthetic_rings.csv data/ground_truth.csv
.\build\evaluate.exe real data/reviewshield_clean.csv
.\build\evaluate.exe planted data/reviewshield_clean.csv data/synthetic_rings.csv data/ground_truth.csv
.\build\benchmark.exe data/reviewshield_clean.csv 11
```

Robustness over 10 generator seeds and harder ring settings (Git Bash; needs `build/ring_generator.exe` and `build/evaluate.exe`; writes only to `build/eval/`):

```bash
bash tools/evaluation_sweep.sh
```

Method, results and limitations: `docs/design_note_evaluation.md`. Flagged groups are suspicious patterns, not proof of fraud.

### Edge-case tests

Whole-pipeline edge cases (empty and malformed files, CRLF and BOM, cliques, duplicates, boundary settings, ties). Run from the project root:

```bash
g++ -std=c++17 -static -Wall -Wextra -Iinclude tests/test_edge_cases.cpp src/analysis_model.cpp src/evaluation.cpp src/scoring.cpp src/group_signals.cpp src/candidate_groups.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp src/csv_loader.cpp -o build/test_edge_cases.exe
./build/test_edge_cases.exe
```

### GUI (Dear ImGui + GLFW + OpenGL 3)

The results are split into five tabs, each with its own charts. Real and synthetic data are loaded separately and labelled on screen.

| Tab | What it shows |
|---|---|
| Overview | Six summary tiles; pie charts of groups by score band, by size, and with or without a timing burst; the score distribution |
| Ranked groups | The ranked table with score, timing and rating bars. Double-click a row (or press Enter) to open it |
| Group details | One group, with Previous / Next buttons and four sub-tabs: **Score** (score gauge, pie of where the points come from, reason, component table), **Timeline** (each member's review on a time line per shared business, densest window shaded), **Ratings** (stars bar chart, pie of reviews inside the window, each member's stars and dates), **Network** (node graph: the members as a network with their similarity edges, or the reviewer-business graph with one line per review), **Reviewers** |
| Compare groups | The top 15 groups as stacked bars of their score components (click one to open it), and a pie of what drives the top groups |
| How scoring works | Pie of the score weights and what each component measures |

Hover any chart or node for exact numbers. Colours: a wine and cream theme (#531B24, #6A2931, #C6B7A2, #E7D8C3, #F3ECE2) with a few muted extra hues for the chart series. The charts are drawn with Dear ImGui's own draw list, so no extra library is needed. The numbers behind them come from `include/ChartData.h` (`src/chart_data.cpp`), which has no GUI code and is tested by `tests/test_chart_data.cpp`. The GUI uses Segoe UI on Windows (DejaVu Sans on Linux) and falls back to Dear ImGui's built-in font if neither is found.

Dear ImGui is included in `third_party/imgui/`, so only GLFW has to be installed. One-time setup: open the **MSYS2 UCRT64** terminal (not Git Bash) and run:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-glfw
```

Then build from Git Bash in the project root (about 15 to 30 s, Dear ImGui is compiled in) and run:

```bash
g++ -std=c++17 -static -Wall -Wextra -Iinclude tests/test_analysis_model.cpp src/analysis_model.cpp src/scoring.cpp src/group_signals.cpp src/candidate_groups.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp src/csv_loader.cpp -o build/test_analysis_model.exe
g++ -std=c++17 -static -Wall -Wextra -Iinclude tests/test_chart_data.cpp src/chart_data.cpp src/analysis_model.cpp src/scoring.cpp src/group_signals.cpp src/candidate_groups.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp src/csv_loader.cpp -o build/test_chart_data.exe
./build/test_chart_data.exe
g++ -std=c++17 -static -Wall -Wextra -Iinclude -Ithird_party/imgui src/gui_main.cpp src/gui_charts.cpp src/chart_data.cpp src/analysis_model.cpp src/scoring.cpp src/group_signals.cpp src/candidate_groups.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp src/csv_loader.cpp third_party/imgui/imgui.cpp third_party/imgui/imgui_draw.cpp third_party/imgui/imgui_tables.cpp third_party/imgui/imgui_widgets.cpp third_party/imgui/backends/imgui_impl_glfw.cpp third_party/imgui/backends/imgui_impl_opengl3.cpp -o build/reviewshield_gui.exe -lglfw3 -lopengl32 -lgdi32
./build/reviewshield_gui.exe
```

Run it from the project root (it opens `data/reviewshield_clean.csv` first). An optional argument opens another review CSV. On Linux, use `-lglfw -lGL` instead of `-lglfw3 -lopengl32 -lgdi32` and leave out `-static` (there is no static OpenGL library). Design: `docs/design_note_gui.md`. Screenshots of every tab: `docs/screenshots/`.

Export candidate groups (real and synthetic are always separate runs; optional third argument sets minJaccard, default 0.7):

```bash
g++ -std=c++17 -static -Wall -Wextra -Iinclude src/export_groups_main.cpp src/candidate_groups.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp src/csv_loader.cpp -o build/export_groups.exe
.\build\export_groups.exe data/reviewshield_clean.csv data/candidate_groups_real
.\build\export_groups.exe data/synthetic_rings.csv data/candidate_groups_synthetic
```

The threshold sweep (`src/threshold_sweep_main.cpp`) reproduces the evidence for the 0.7 default. Algorithms and complexity: `docs/design_note_candidate_groups.md`. Candidate groups are suspicious patterns, not proof of fraud.

## Project status

| Step | Status |
|---|---|
| Dataset extraction and duplicate cleaning | Done |
| Synthetic ring generator | Done |
| CSV loader, bipartite graph | Done |
| Jaccard, edges, DSU / BFS, candidate groups | Done (default minJaccard 0.7; DSU and BFS, no DFS) |
| Sliding window, scoring, ranking | Done (24 h window; initial weights, to be tuned; min-heap top-k) |
| Evaluation (precision, recall, false positives, timing) | Done (synthetic and real reported separately) |
| GUI | Done (Dear ImGui: five tabs with pie charts, bar charts, a review timeline, node graphs, the ranked table and group details) |
| Edge-case tests, report, demo script | Done (`tests/test_edge_cases.cpp`, `docs/report.md`, `docs/demo_script.md`) |
| v1.0 tag | Tagged after the finalisation pull request is merged |

## Team and work split

| Person | Responsibility |
|---|---|
| Saleha Eman | First half: repo setup, ring generator, CSV loader, graph, Jaccard, DSU / BFS, candidate groups |
| Warisha Irshad | Second half: sliding window, scoring and ranking, evaluation, GUI, testing, final documentation |

Full context, decisions and roadmap: [`docs/ReviewShield_Project_Context.docx`](docs/ReviewShield_Project_Context.docx). Report draft: [`docs/report.md`](docs/report.md). Demo script: [`docs/demo_script.md`](docs/demo_script.md).

## Git workflow

- `main` always builds and works. Nobody commits directly to it.
- One branch per task: `feature/<task>` (for example `feature/csv-loader`).
- Every branch is merged through a pull request reviewed by the other team member.
- Small commits with clear messages.
- Milestone tags: `v0.1-engine` (first half handed over), `v1.0` (final demo).

## References

- Yelp Open Dataset: https://business.yelp.com/data/resources/open-dataset/
- Mukherjee, Liu, Glance. *Spotting Fake Reviewer Groups in Consumer Reviews.* WWW 2012.
- Rayana, Akoglu. *Collective Opinion Spam Detection: Bridging Review Networks and Metadata.* KDD 2015.
- Hussain et al. *Spammer group detection and diversification of customers' reviews.* PeerJ Computer Science, 2021.

## License and data use

Academic project. The dataset is derived from the Yelp Open Dataset and is used under its educational and academic terms. Do not redistribute the data outside the course.
