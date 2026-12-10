# Design note: evaluation (second half, Phase 5)

Author: Warisha Irshad (drafted with an AI assistant).

A flagged group is a **suspicious pattern, not proof of fraud**. Precision and recall below are measured against **planted synthetic rings only**. The real data has no fraud labels, so nothing here says whether any real review is fake.

## 1. What was added

| File | Contents |
|---|---|
| `include/Evaluation.h`, `src/evaluation.cpp` | `loadGroundTruth`, `setJaccard`, `evaluateGroups` (group- and reviewer-level precision and recall), `flagByScore` |
| `src/evaluate_main.cpp` | `evaluate synthetic`, `evaluate real`, `evaluate planted` (see section 3) with a threshold sweep |
| `src/benchmark_main.cpp` | Median run time per pipeline stage |
| `tools/evaluation_sweep.sh` | 10 generator seeds × 7 ring settings, planted into the real data |
| `tests/test_evaluation.cpp`, `tests/data/small_truth.csv` | Hand-made rings and groups with known answers |

`ground_truth.csv` is read only by `evaluation.cpp` (through `evaluate_main.cpp`). The detection pipeline that produces the scores is the same code `rank_groups` uses, with the same defaults (minJaccard 0.7, window 24 h, weights from `docs/design_note_signals.md`).

## 2. Definitions

- **Flagged:** a candidate group with `totalScore >= 60` (`kDefaultFlagScore`). 60 was fixed before running the evaluation as a round value above the middle of the 0-100 range. Section 4 shows the effect of other thresholds.
- **Match:** a flagged group matches a planted ring when the Jaccard similarity of their reviewer sets is at least 0.5 (`kDefaultMatchOverlap`). Both groups that are slightly too big (a real reviewer chained in) and slightly too small (a ring split) still count.
- **Precision** = flagged groups that match a ring / flagged groups.
- **Recall** = rings matched by at least one flagged group / planted rings.
- **Reviewer level:** flagged reviewers who are ring members (true positives), flagged reviewers who are not (false positives), ring members in no flagged group (false negatives).
- **False positives in real data:** groups flagged when only `reviewshield_clean.csv` is loaded. The real data contains no planted rings, so for the planted-ring test every one of them is a false positive. That does **not** mean the group is innocent or guilty. We simply have no label for it.

## 3. Three kinds of run (always reported separately)

| Run | Input | What it answers |
|---|---|---|
| `evaluate synthetic` | `synthetic_rings.csv` only | Are the planted rings recovered when nothing else is present? |
| `evaluate real` | `reviewshield_clean.csv` only | How many real groups would be flagged? |
| `evaluate planted` | both files, combined **in memory only** | Do planted rings still stand out, and stay intact, among real reviewers? |

The planted run is the most realistic test, because the rings use real business IDs and real date ranges. The two files are never merged on disk. The output header says "REAL + PLANTED SYNTHETIC".

## 4. Results (measured; minJaccard 0.7, window 24 h, threshold 60)

### 4.1 Synthetic only (`data/synthetic_rings.csv`, seed 42, 8 rings)

Precision 1.000 (8 of 8), recall 1.000 (8 of 8). Reviewer level: 45 ring members flagged, 0 others, 0 missed. Ring scores: 78.0 to 89.1.

| Threshold | 30-70 | 80 | 90 |
|---|---|---|---|
| Recall | 1.000 | 0.750 | 0.000 |

### 4.2 Real only (`data/reviewshield_clean.csv`)

| Threshold | 30 | 40 | 50 | 60 | 70+ |
|---|---|---|---|---|---|
| Real groups flagged (of 301) | 206 | 12 | 2 | **0** | 0 |

Highest real score: 52.5. At the default threshold, no real group is flagged. At 50 two would be: both are pairs where the two reviewers posted on one of their two shared businesses within 24 h (see `docs/design_note_signals.md` section 12). They are suspicious patterns at most, and quite possibly chance.

### 4.3 Real + planted synthetic (seed 42, combined in memory)

309 candidate groups (301 real + 8 rings). Every ring is recovered as its own group with overlap 1.0 (no real reviewer was chained into a ring).

| Threshold | 30 | 40 | 50 | 60 | 70 | 80 | 90 |
|---|---|---|---|---|---|---|---|
| Flagged | 214 | 20 | 10 | 8 | 8 | 6 | 0 |
| Precision | 0.037 | 0.400 | 0.800 | 1.000 | 1.000 | 1.000 | 0 |
| Recall | 1.000 | 1.000 | 1.000 | 1.000 | 1.000 | 0.750 | 0 |

### 4.4 Robustness: 10 seeds × 7 ring settings, planted into real data

`bash tools/evaluation_sweep.sh` (seeds 1-10; the other generator options are left at their defaults unless named). Threshold 60.

| Ring setting | Pooled precision | Pooled recall | Worst seed recall | Real groups flagged |
|---|---|---|---|---|
| Default (reviews within 6 h, 3-6 businesses, 4-8 members) | 80/80 = 1.000 | 80/80 = 1.000 | 1.000 | 0 |
| Reviews spread over 48 h | 80/80 = 1.000 | 80/80 = 1.000 | 1.000 | 0 |
| Reviews spread over 72 h | 80/80 = 1.000 | 80/80 = 1.000 | 1.000 | 0 |
| Reviews spread over 168 h (1 week) | 70/70 = 1.000 | 70/80 = 0.875 | 0.625 | 0 |
| Only 2 businesses per ring | 80/80 = 1.000 | 80/80 = 1.000 | 1.000 | 0 |
| Only 2-3 members per ring | 80/80 = 1.000 | 80/80 = 1.000 | 1.000 | 0 |
| 2-3 members and 2 businesses | 76/76 = 1.000 | 76/80 = 0.950 | 0.750 | 0 |

Ring scores fall as rings get harder. Lowest ring score per setting: 74.0 (default), 60.9 (72 h), 56.7 (168 h), 43.8 (2-3 members and 2 businesses). Recall drops when ring members spread their reviews over a week (most of the timing signal is lost with a 24 h window), and when rings are as small as the smallest natural real groups (pairs or triples with only 2 shared businesses, which the size and shared-business components score 0).

### 4.5 How to read these numbers

- **Precision is 1.000 in every run because no real group scores 60 or more** (real maximum 52.5). With the threshold lowered to 50, two real groups would join the flagged list. The margin between the highest real score and the lowest default-ring score (52.5 vs 74.0) is what makes the result look perfect.
- **The planted rings are easy by design.** Every member reviews every ring business (so their Jaccard is 1.0), the ratings are the same base value ±1, and the posting times fall inside a fixed window. The score rewards exactly these properties. Real coordinated groups could overlap only partly, spread their timing and vary their ratings. The generator (first half, decided design) cannot produce partial overlap, so this is **not tested**.
- **Threshold choice:** 60 was fixed beforehand, but on seed 42 any threshold above 52.5 (highest real score) and up to 78.0 (lowest ring score) gives the same result. That is a property of these rings, not a general guarantee.
- **Real-data "false positives"** count real groups flagged without a planted label. Some real coordination could exist and we would not know. Real-data results are exploratory observations, not evidence of fraud.

## 5. Run time

`benchmark data/reviewshield_clean.csv 11`: median of 11 runs, milliseconds. Measured on the development container (Linux, Intel Xeon 2.1 GHz, g++ 13.3). **Not yet measured on the team's Windows machines.** Re-run there before quoting numbers in the report.

| Stage | -O0 (default build) | -O2 | Complexity (design notes) |
|---|---|---|---|
| Load CSV (18,640 rows) | 55.6 | 20.9 | O(N) |
| Build graph | 14.6 | 4.5 | O(N log d) |
| Jaccard edges | 24.9 | 9.0 | O(sum of r_b²) |
| Groups, DSU | 1.5 | 0.31 | O(E α(V)) + O(V) |
| Groups, BFS (check only) | 2.0 | 0.37 | O(V + E) |
| Review index | 10.3 | 2.9 | O(N) |
| Signals (301 groups) | 1.4 | 0.26 | O(sum of m_b log m_b) |
| Scoring | 0.16 | 0.14 | O(G × shared businesses) |
| Top-10, min-heap | 0.017 | 0.004 | O(G log k) |
| Full sort (comparison) | 0.072 | 0.025 | O(G log G) |
| **Total (DSU path, no BFS/sort)** | **109** | **38** | |

Loading the CSV dominates. All detection steps after the graph take under 10 ms at -O2. With only 301 groups, the heap-versus-sort difference is real but tiny in absolute terms. On the synthetic file alone (197 rows) the whole pipeline takes about 0.3 ms.

## 6. Correction to the context document (Section 4.4)

The context document says that in the original file no business had more than one review on any single day. For `reviewshield_clean.csv` that is not the case. It has 489 (business, calendar day) pairs with more than one review, across 171 of the 200 businesses, with up to 25 reviews of one business on one day. Suggested wording for Section 4.4 and the report:

> *Rare group bursts.* Same-day reviews of a business are common in the real data, but members of a candidate group almost never post close together: at a 24-hour window only 7 of 301 real groups have two members posting on the same business within 24 hours, each on only one business. The timing signal is therefore evaluated mainly on synthetic rings.

The README limitation has been updated to match. The context `.docx` itself has not been edited.

## 7. Tests

`tests/test_evaluation.cpp`: ground-truth loading (blank lines, bad rows, missing file), set Jaccard, perfect detection, partial match plus false positive plus missed ring (with reviewer-level counts), overlap below and at a stricter match rule, two groups hitting one ring, nothing flagged, no rings, and the inclusive threshold in `flagByScore`.
