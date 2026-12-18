# ReviewShield: Detecting Coordinated Fake-Review Campaigns

**Data Structures and Algorithms, semester project**
Saleha Eman and Warisha Irshad

*Draft, 10 Dec 2026. Items marked **[TO DO]** must be filled in or checked before submission.*

> Throughout this report, a flagged group is a **suspicious pattern, not proof of fraud**.

---

## Abstract

ReviewShield looks for groups of reviewers who may be coordinating to inflate or deflate a business's rating. It uses only behaviour: which businesses each reviewer reviewed, the stars they gave, and when they posted. It never reads review text. It builds a bipartite reviewer–business graph from a 200-business subset of the Yelp Open Dataset (18,640 reviews). It links reviewers who share at least two businesses with Jaccard similarity ≥ 0.7, and finds candidate groups as connected components (DSU, checked against BFS). For each group it computes a per-business sliding-window timing signal and a rating-similarity signal, combines them with overlap and size into a 0–100 suspicion score, and ranks the groups with a size-k min-heap. Results are shown on the command line and in a Dear ImGui GUI.

The real data has no fraud labels, so detection quality is measured on synthetic rings planted by our own generator. At the default threshold, the planted rings are recovered with precision 1.0 and recall 1.0, both alone and mixed into the real data. No real group reaches the threshold. Recall falls to 0.875 when ring members spread their reviews over a week. These rings are easy by construction, so the numbers show that the pipeline works as designed, not how it would perform against real campaigns.

## 1. Introduction

Fake-review campaigns are often run by groups rather than individuals: several accounts review the same businesses, give similar ratings, and post close together in time (Mukherjee et al., 2012). Looking at one review at a time misses this. ReviewShield studies the relationships between reviewers instead.

**Goal.** Given reviews (reviewer, business, stars, timestamp), find reviewer groups whose joint behaviour looks coordinated, rank them, and explain each ranking.

**Scope.** Behaviour and relationships only, with no text analysis. We do not process the full Yelp dataset (about 7 million reviews), and we never claim that a group is proven fraud.

## 2. Data

### 2.1 Real data

`data/reviewshield_clean.csv` is a subset of the Yelp Open Dataset: 200 businesses (82 to 100 reviews each), 15,595 reviewers and 18,640 reviews from 2005-06-27 to 2022-01-19. 537 repeat reviews of the same business by the same user were removed (the latest was kept). Columns: `review_id, user_id, business_id, stars, review_date` (`YYYY-MM-DD HH:MM:SS`).

Properties that matter for detection:
- Most reviewers write one review. Only 1,907 reviewers have 2 or more reviews, and 116 have 5 or more.
- Ratings lean high (7,511 five-star and 5,550 four-star reviews), so similar ratings happen naturally.
- Same-day reviews of a business are common (489 business-days with more than one review, across 171 businesses). It is rare for members of one candidate group to post close together (see 5.2).

### 2.2 Synthetic data

The dataset has no fraud labels, so we plant artificial rings with `tools/ring_generator.cpp` (seeded `std::mt19937`).
- Each run makes 8 rings of 4 to 8 reviewers, each ring reviewing 3 to 6 real businesses.
- Each ring's ratings are one base value (1 or 5 stars), with about 30% of reviews one star off.
- Each ring's reviews of a business fall within 6 hours, on a date inside that business's real date range.
- Output is `data/synthetic_rings.csv` (same format, reviewer IDs `SYN_R<ring>_U<member>`) and `data/ground_truth.csv`.

Only the evaluation code reads the ground truth. Real and synthetic results are always reported separately and labelled.

## 3. System design

### 3.1 Pipeline

1. **Load** the CSV into `Review` structs. Bad rows are skipped and counted, never crash the program.
2. **Map IDs** (`unordered_map<string,int>`) and **build the bipartite graph**: reviewer → `set<int>` of businesses, business → `vector<int>` of reviewers.
3. **Reviewer edges:** pairs sharing ≥ 2 businesses with Jaccard ≥ 0.7, found without comparing all pairs.
4. **Candidate groups:** connected components with DSU (BFS gives identical output).
5. **Signals** for each group and shared business: sliding-window timing and rating similarity.
6. **Score** each group (0–100) and write a reason.
7. **Rank** with a min-heap of size k.
8. **Show** the results (`rank_groups`, GUI) and **evaluate** them against planted rings (`evaluate`).

### 3.2 Data structures and algorithms

| Step | Data structure / algorithm | Time | Space |
|---|---|---|---|
| Load | one pass | O(N) | O(N) |
| ID map, graph | `unordered_map`, `vector<set<int>>`, `vector<vector<int>>` | O(N log d) | O(N) |
| Edges | per business, count shared businesses for reviewers listed under it (hash map keyed by packed pair) | O(Σ r_b²) | O(pairs seen) |
| Groups | DSU with path halving and union by size; BFS for checking | O(E α(V)) + O(V); BFS O(V + E) | O(V + E) |
| Review lookup | `unordered_map` keyed by (reviewer, business) | O(N) build, O(1) lookup | O(N) |
| Timing | sort + two-pointer sliding window per shared business | O(m log m) | O(m) |
| Rating | mean and standard deviation per shared business | O(m) | O(1) |
| Ranking | min-heap of size k (`std::priority_queue`) | O(G log k) | O(k) |

N = reviews, d = businesses per reviewer, r_b = reviewers of business b, V = reviewers, E = edges, m = group members who reviewed one business, G = groups.

**Why not all pairs.** Comparing all 15,595 reviewers pairwise would need about 1.2 × 10⁸ Jaccard computations. Pairs are reached only through businesses they share, which costs about Σ r_b² ≈ 200 × 93² ≈ 1.7 million loop steps.

**Why 0.7.** Connected components "chain": A–B and B–C linked puts A and C together although they share nothing. A threshold sweep on real data gave a largest group of 946 reviewers at 0.0, 256 at 0.5, and 8 at 0.7 (and 0.9). We chose 0.7 from the real-data group sizes. Synthetic rings cannot separate 0.5, 0.7 and 0.9 (all their edges have Jaccard 1.0).

### 3.3 Signals

For each candidate group and each shared business (reviewed by at least 2 members), only the members' own reviews are used:
- **Timing.** Sort the timestamps. A right pointer moves forward and a left pointer advances while the span exceeds the window (default 24 h). The largest count that fits is `maxInWindow`. `burstFraction = maxInWindow / m` if `maxInWindow ≥ 2`, otherwise 0. The group's timing score is the mean over its shared businesses.
- **Rating similarity.** `1 − σ/2`, where σ is the population standard deviation of the members' stars (σ ≤ 2 on a 1–5 scale). The group's rating score is the mean over shared businesses.

### 3.4 Suspicion score

Five components in [0, 1], weighted and scaled to 0–100:

| Component | Definition | Weight |
|---|---|---|
| Timing | timing score | 0.35 |
| Rating | rating score | 0.20 |
| Overlap | average Jaccard of the group's edges | 0.15 |
| Shared businesses | 2 → 0, 6 or more → 1 | 0.15 |
| Group size | 2 → 0, 8 or more → 1 | 0.15 |

Timing has the largest weight because shared businesses and similar stars occur naturally, while posting together is the least likely by chance. Pairs and groups sharing only the minimum two businesses get 0 for size and shared businesses, because these occur by chance. The weights are initial values chosen from these principles, not fitted to data. Every group gets a plain-language reason that ends with "Suspicious pattern, not proof of fraud."

### 3.5 Interfaces

- `rank_groups`: ranked table plus details for each group (shared businesses, stars, burst times).
- `evaluate` and `benchmark`: evaluation and timing (Section 5).
- **GUI** (Dear ImGui + GLFW + OpenGL 3): loads real or synthetic data, each with a labelled banner, has sliders for window, minJaccard and k, and splits the results into five tabs. **Overview** has summary tiles, pie charts of groups by score band, size and timing burst, and the score distribution. **Ranked groups** is the ranked table. **Group details** shows one group on four sub-tabs: a score gauge and a pie of the score components with the reason, a timeline of the members' reviews per shared business with the densest window shaded, a stars bar chart with each member's stars and dates, a node graph (the members as a network of similarity edges, or the reviewer-business graph of the group), and the reviewers. **Compare groups** shows the top 15 groups' scores as stacked bars, and **How scoring works** shows the weights as a pie with an explanation of each component. Charts are drawn with Dear ImGui's draw list (no extra library). The GUI's logic is in `AnalysisModel` and `ChartData`, which are tested without a window. See `docs/screenshots/`.

## 4. Implementation and testing

C++17, g++, no build system. Each program is one `g++` line (README) with `-static`, which MSYS2 UCRT g++ 14.2 on Windows needs to link. Git with feature branches, a pull request for each step, and tags `v0.1-engine` (first half) and `v1.0`.

Nine test programs (each prints `All tests passed.`):

| Test | Covers |
|---|---|
| `test_csv_loader` | timestamps, leap days, malformed rows |
| `test_bipartite_graph` | ID mapping, duplicates, degrees |
| `test_jaccard_edges` | Jaccard values, edge rule, default threshold |
| `test_candidate_groups` | DSU, DSU vs BFS agreement, chaining |
| `test_group_signals` | sliding window (boundaries, unsorted, zero window), std dev, duplicates |
| `test_scoring` | components, score values, reason wording, heap vs sort for every k, ties |
| `test_evaluation` | ground-truth loading, matching rule, precision and recall corner cases |
| `test_analysis_model` | GUI data side, score breakdown, member pairs for the network view, error handling |
| `test_chart_data` | chart numbers: histogram bins and clamping, group sizes, score bands, burst and star counts, top-k cutoff, time extent |
| `test_edge_cases` | empty, header-only and all-bad files, CRLF + BOM, 10-member clique, duplicate pairs, chaining, threshold boundaries, NaN or huge settings, ties, repeat runs, DSU = BFS on real data |

The edge-case tests found one bug: a window of NaN or an extremely large number of hours was accepted, and converting it to seconds could overflow. Such values are now rejected.

## 5. Evaluation

**Definitions.** A group is *flagged* when its score is ≥ 60 (fixed before evaluation). A flagged group *matches* a planted ring when the Jaccard similarity of their reviewer sets is ≥ 0.5. Precision = matching flagged groups / flagged groups. Recall = rings matched / rings.

### 5.1 Synthetic only (seed 42, 8 rings)

Precision 1.000, recall 1.000. Reviewer level: 45 ring members flagged, 0 others. Ring scores range from 78.0 to 89.1.

### 5.2 Real only, exploratory

| Threshold | 30 | 40 | 50 | 60 | 70 |
|---|---|---|---|---|---|
| Real groups flagged (of 301) | 206 | 12 | 2 | **0** | 0 |

Real scores range from 15.0 to 52.5 (median 31.2). 213 of the 301 groups are pairs. At a 24 h window, only 7 groups have two members posting on the same business within 24 hours, each on one business only. The top real groups are pairs that easily could be chance. Real-data results are observations, not evidence of fraud.

### 5.3 Real + planted rings (combined in memory)

| Threshold | 40 | 50 | 60 | 70 | 80 |
|---|---|---|---|---|---|
| Precision | 0.400 | 0.800 | 1.000 | 1.000 | 1.000 |
| Recall | 1.000 | 1.000 | 1.000 | 1.000 | 0.750 |

Every ring is recovered intact (overlap 1.0): no real reviewer was chained into a ring.

### 5.4 Robustness (10 seeds per setting, planted into real data, threshold 60)

| Ring setting | Precision | Recall | Worst seed |
|---|---|---|---|
| Default (6 h, 3–6 businesses, 4–8 members) | 1.000 | 1.000 | 1.000 |
| Reviews spread over 48 h / 72 h | 1.000 | 1.000 | 1.000 |
| Reviews spread over 1 week | 1.000 | 0.875 | 0.625 |
| 2 businesses per ring | 1.000 | 1.000 | 1.000 |
| 2–3 members per ring | 1.000 | 1.000 | 1.000 |
| 2–3 members and 2 businesses | 1.000 | 0.950 | 0.750 |

### 5.5 Run time

Median of 11 runs on the real file. **[TO DO: replace with numbers from `benchmark` on our own PC and state its CPU.]** Numbers measured on a Linux development machine (Intel Xeon 2.1 GHz, g++ 13, -O2):

| Stage | ms |
|---|---|
| Load CSV | 20.9 |
| Build graph | 4.5 |
| Jaccard edges | 9.0 |
| Groups (DSU) | 0.31 |
| Review index | 2.9 |
| Signals | 0.26 |
| Scoring | 0.14 |
| Top-10 min-heap | 0.004 |
| **Total** | **38.2** |

Reading the CSV dominates. Everything after the graph takes under 10 ms.

### 5.6 Discussion

The perfect precision comes from a gap: the highest real score (52.5) is below the lowest score of a default ring (74.0). That gap is partly by construction. The planted rings have identical business sets, tight timing and similar ratings, which are exactly what the score rewards. Rings that are hard to tell apart from natural co-reviewing (spread-out timing, very small groups) are missed more often. Real campaigns that overlap only partly were not tested, because the generator cannot produce them.

## 6. Limitations

- **No fraud labels.** Nothing here shows that any real review is fake. Real-data "false positives" are groups flagged without a planted label.
- **Synthetic rings are idealised.** Members review exactly the same businesses, so planted edges all have Jaccard 1.0.
- **Natural co-reviewing.** Most real groups are pairs sharing two businesses, probably by chance.
- **Initial weights and threshold.** These were chosen from principles, not fitted. Other weights would change the ranking.
- **Chaining** is reduced at minJaccard 0.7 but not ruled out.
- **Sample size.** 200 businesses, a small slice of Yelp.

## 7. Ethics and wording

The program output, GUI and this report call flagged groups "suspicious patterns, not proof of fraud". A score is a reason to look closer, not a verdict. Synthetic data is labelled wherever it appears, and real reviewer IDs are shown only as Yelp's anonymous IDs.

## 8. Contributions

| Person | Work |
|---|---|
| Saleha Eman | Repository setup, synthetic ring generator, CSV loader, ID mapping and bipartite graph, Jaccard edges, DSU and BFS candidate groups, threshold sweep, handoff export (tag v0.1-engine) |
| Warisha Irshad | Sliding-window timing and rating signals, suspicion score and min-heap ranking, evaluation and timing, Dear ImGui GUI, edge-case tests, report and demo |

The Git history and pull requests show each person's commits. **[TO DO: both check this table.]**

## 9. Conclusion

ReviewShield runs end to end. It goes from a review CSV to a ranked, explained list of suspicious groups in about 0.04 s on the real data (optimised build, Linux), and it shows the list in a GUI. Each step uses a data structure chosen for its cost: hashing for IDs and lookups, adjacency sets for the graph, pair counting through shared businesses instead of all pairs, DSU for components, a sorted sliding window for timing, and a min-heap for top-k. On planted rings it recovers every default ring without flagging any real group. On the real data it finds no group that stands out the way planted rings do. That is an observation about this sample, not a statement about fraud. Possible next steps are rings with partial overlap, weights fitted on labelled data (for example YelpNYC, if access is granted), and a timing window that adapts to each business's review rate.

## References

- Yelp Open Dataset. https://business.yelp.com/data/resources/open-dataset/
- A. Mukherjee, B. Liu, N. Glance. *Spotting Fake Reviewer Groups in Consumer Reviews.* WWW 2012.
- S. Rayana, L. Akoglu. *Collective Opinion Spam Detection: Bridging Review Networks and Metadata.* KDD 2015.
- N. Hussain et al. *Spammer group detection and diversification of customers' reviews.* PeerJ Computer Science, 2021.
- O. Cornut et al. *Dear ImGui*, version 1.90.1. https://github.com/ocornut/imgui

## Appendix: reproducing the results

From the project root, with the build lines in README.md:

    ./build/rank_groups.exe data/reviewshield_clean.csv 10
    ./build/evaluate.exe synthetic data/synthetic_rings.csv data/ground_truth.csv
    ./build/evaluate.exe real data/reviewshield_clean.csv
    ./build/evaluate.exe planted data/reviewshield_clean.csv data/synthetic_rings.csv data/ground_truth.csv
    bash tools/evaluation_sweep.sh
    ./build/benchmark.exe data/reviewshield_clean.csv 11
    ./build/reviewshield_gui.exe
