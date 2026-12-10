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
- The real data has almost no same-day review bursts, so timing detection is evaluated mainly on synthetic rings.
- Natural co-reviewing does not imply coordination.
- Detection quality (precision, recall) is measured against synthetic rings only.

The raw Yelp JSON files and the SQLite database are **not** in this repository.

## Repository structure

```
ReviewShield/
├── data/        reviewshield_clean.csv, synthetic_rings.csv, ground_truth.csv
├── tools/       ring_generator.cpp
├── src/         C++ source (loader, graph, similarity, grouping, scoring, GUI)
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

### Build the synthetic ring generator

```bash
g++ -std=c++17 -O2 tools/ring_generator.cpp -o build/ring_generator.exe
```

### Run the generator

```bash
.\build\ring_generator.exe --seed 42
```

The generator reads the cleaned review dataset and produces:

- `data/synthetic_rings.csv` — review data containing the generated synthetic rings.
- `data/ground_truth.csv` — ground-truth labels for evaluating detection results.

The seed can be changed to generate a different set of synthetic rings while keeping results reproducible for the same seed.

**Note:** The first-half engine (loader, graph, Jaccard edges, candidate groups, export) is complete. Timing and rating signals, scoring and the ranked command-line output are in place. Evaluation and the GUI are still under development.

### Build and run the first-half engine

Run from the project root. Tests print `All tests passed.`

```bash
g++ -std=c++17 -Wall -Wextra -Iinclude tests/test_csv_loader.cpp src/csv_loader.cpp -o build/test_csv_loader.exe
g++ -std=c++17 -Wall -Wextra -Iinclude tests/test_bipartite_graph.cpp src/bipartite_graph.cpp -o build/test_bipartite_graph.exe
g++ -std=c++17 -Wall -Wextra -Iinclude tests/test_jaccard_edges.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp -o build/test_jaccard_edges.exe
g++ -std=c++17 -Wall -Wextra -Iinclude tests/test_candidate_groups.cpp src/candidate_groups.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp -o build/test_candidate_groups.exe
```

### Build and run the timing, rating and scoring stage

Tests (print `All tests passed.`):

```bash
g++ -std=c++17 -Wall -Wextra -Iinclude tests/test_group_signals.cpp src/group_signals.cpp src/candidate_groups.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp -o build/test_group_signals.exe
g++ -std=c++17 -Wall -Wextra -Iinclude tests/test_scoring.cpp src/scoring.cpp -o build/test_scoring.exe
```

Signal summary and ranked command-line output (real and synthetic are always separate runs). `signals_stats` takes optional window hours (default 24) and minJaccard; `rank_groups` takes optional top k (default 10), window hours and minJaccard:

```bash
g++ -std=c++17 -Wall -Wextra -Iinclude src/signals_stats_main.cpp src/group_signals.cpp src/candidate_groups.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp src/csv_loader.cpp -o build/signals_stats.exe
g++ -std=c++17 -Wall -Wextra -Iinclude src/rank_groups_main.cpp src/scoring.cpp src/group_signals.cpp src/candidate_groups.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp src/csv_loader.cpp -o build/rank_groups.exe
.\build\signals_stats.exe data/reviewshield_clean.csv 24
.\build\rank_groups.exe data/reviewshield_clean.csv 10
.\build\rank_groups.exe data/synthetic_rings.csv 10
```

Design, formula and measured results: `docs/design_note_signals.md`. A ranked group is a suspicious pattern, not proof of fraud.

Export candidate groups (real and synthetic are always separate runs; optional third argument sets minJaccard, default 0.7):

```bash
g++ -std=c++17 -Wall -Wextra -Iinclude src/export_groups_main.cpp src/candidate_groups.cpp src/jaccard_edges.cpp src/bipartite_graph.cpp src/csv_loader.cpp -o build/export_groups.exe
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
| Evaluation (precision, recall, false positives) | Not started |
| GUI | Not started |

## Team and work split

| Person | Responsibility |
|---|---|
| Saleha Eman | First half: repo setup, ring generator, CSV loader, graph, Jaccard, DSU / BFS, candidate groups |
| Warisha Irshad | Second half: sliding window, scoring and ranking, evaluation, GUI, testing, final documentation |

Full context, decisions and roadmap: [`docs/ReviewShield_Project_Context.docx`](docs/ReviewShield_Project_Context.docx).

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
