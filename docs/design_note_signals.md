# Design note: timing and rating signals (second half, Phase 4 part 1)

Author: Warisha Irshad (drafted with an AI assistant; to be reviewed by Saleha Eman through the pull request).

A group with strong signals is a **suspicious pattern, not proof of fraud**. The real data has no fraud labels.

## 1. What was added

| File | Contents |
|---|---|
| `include/SuspiciousGroup.h` | `BusinessSignal` (per shared business) and `SuspiciousGroup` (candidate group + signals + score + reason) |
| `include/GroupSignals.h`, `src/group_signals.cpp` | `ReviewIndex`, `maxInWindow` (sliding window), `populationStdDev`, `computeSignals`, `computeAllSignals` |
| `src/signals_stats_main.cpp` | Summary of both signals for one CSV (real and synthetic run separately) |
| `tests/test_group_signals.cpp` | Hand-made reviews with known answers |

`SuspiciousGroup` holds the whole `CandidateGroup` as a member (`candidate`) instead of copying its three fields, so a change to `CandidateGroup` cannot leave the two structs out of step. `totalScore` and `reason` stay empty here; the scoring step fills them.

## 2. Looking up a member's review

Candidate groups hold only integer IDs. `ReviewIndex` maps the packed key `(reviewer << 32) | business` to the position of that review in the loaded `vector<Review>` (`unordered_map`, O(N) to build, O(1) per lookup). If a pair appears twice, the latest review is kept, the same rule as the dataset cleaning, and the extra rows are counted (0 on both data files). The index keeps a reference to the review vector, which must outlive it.

## 3. Timing signal: per-business sliding window

For each shared business of a group (a business reviewed by at least 2 members):

1. Collect the timestamps of the members' reviews of that business (m values).
2. Sort them, then move two pointers: `right` walks forward, `left` advances while `t[right] - t[left] > window`. The largest `right - left + 1` is `maxInWindow`. Window boundaries are inclusive.
3. `burstFraction = maxInWindow / m` if `maxInWindow >= 2`, else 0 (one review alone is not a burst).

`timingScore` = mean `burstFraction` over the group's shared businesses, in [0, 1]. `burstBusinesses` counts shared businesses with `maxInWindow >= 2`.

Only the group members' reviews are used. Other reviewers posting the same day say nothing about whether the group acted together.

**Window:** default 24 hours (`kDefaultWindowSeconds`), a parameter of `computeSignals`. The ring generator plants each ring's reviews of a business within 6 hours (`--window-hours` default), so 24 h catches them with margin. The window choice is open to tuning, like the scoring weights.

## 4. Rating-similarity signal

For each shared business: mean, population standard deviation and range (max - min) of the members' stars. `ratingSimilarity = 1 - stdDev / 2`, clipped to [0, 1]. On a 1-5 scale the population standard deviation is at most 2 (half the values at 1, half at 5), so identical ratings give 1 and a 1-versus-5 split gives 0. `ratingScore` = mean over shared businesses.

Limitation: real Yelp ratings lean towards 4 and 5 stars (7,511 five-star reviews out of 18,640), so similar ratings happen naturally. Rating similarity on its own is weak evidence; it is meant to be combined with timing and overlap in the score.

## 5. Complexity

m_b = group members who reviewed business b; sum over a group's shared businesses.

| Step | Time | Space |
|---|---|---|
| Build `ReviewIndex` | O(N) expected | O(N) |
| One group | O(sum of m_b log m_b) (sort per business; the window pass itself is O(m_b)) | O(max m_b) |
| All groups | O(total member-business pairs × log of the largest m_b) | O(number of groups × shared businesses) |

Without sorting, checking every pair of timestamps would be O(m_b^2) per business; sorting plus two pointers avoids that.

## 6. Results (measured, minJaccard 0.7)

Commands (from the project root):

    build/signals_stats data/reviewshield_clean.csv 24
    build/signals_stats data/synthetic_rings.csv 24

### Real data (`reviewshield_clean.csv`), exploratory only

| Window | Groups | Groups with a burst on ≥ 1 shared business | Burst on every shared business |
|---|---|---|---|
| 6 h | 301 | 3 | 0 |
| 24 h | 301 | 7 | 0 |
| 168 h (1 week) | 301 | 17 | 0 |

At 24 h the 7 groups with a burst are sizes 2 to 5 with 2 to 4 shared businesses; each has exactly one shared business where two members posted within 24 h, and no group posts together on more than one business. Rating score: 98 groups in [0.8, 1], 133 in [0.6, 0.8); 26 groups gave identical stars on every shared business. These are observations, not evidence of coordination.

### Synthetic data (`synthetic_rings.csv`), planted rings

8 candidate groups (the generator planted 8 rings, seed 42). At both 6 h and 24 h every group has a burst on every shared business (timing score in [0.8, 1] for all 8). Rating score: 3 groups in [0.8, 1], 5 in [0.6, 0.8) (the generator gives about 30% of ring reviews a rating one star away from the ring's base rating).

Synthetic results show the signal works on rings built to have it. They do not show how real coordinated groups behave.

## 7. Finding that affects the context document

The context document (Section 4.4) says no business had more than one review on any single day. That is **not true of `reviewshield_clean.csv`**: it has 489 (business, calendar day) pairs with more than one review, spread over 171 of the 200 businesses, with up to 25 reviews of one business on one day; 190 businesses have two reviews within some 24-hour window. Same-day reviews are common at the business level. What is rare is *candidate group members* posting close together (7 of 301 groups at 24 h). The limitation should be reworded before it goes into the report. (Checked with a short script over the CSV; the claim may have referred to a different file or check.)

## 8. Tests

`tests/test_group_signals.cpp`: sliding window (empty, single, unsorted input, inclusive boundary, densest window later in time, zero window, invalid window), standard deviation, `ReviewIndex` lookups and duplicate handling, signals for a hand-made ring and a hand-made non-burst pair, a wider window turning the pair into a burst, and empty groups.

---

# Phase 4 part 2: suspicion score and top-k ranking

Separate branch (`feature/scoring-ranking`, based on `feature/sliding-window`).

## 9. What was added

| File | Contents |
|---|---|
| `include/Scoring.h`, `src/scoring.cpp` | `ScoreWeights`, `computeScore`, `buildReason`, `scoreAll`, `topKByHeap` (min-heap), `rankAllBySort` |
| `src/rank_groups_main.cpp` | End-to-end command-line version: ranked table plus details per group |
| `tests/test_scoring.cpp` | Components, score values, reason wording, heap vs sort for every k, ties |

## 10. Score formula

Five components, each in [0, 1], combined with weights that add up to 1:

| Component | Value | Weight |
|---|---|---|
| Timing | `timingScore` | 0.35 |
| Rating | `ratingScore` | 0.20 |
| Overlap | `avgJaccard` | 0.15 |
| Shared businesses | 2 → 0, 6 or more → 1, linear | 0.15 |
| Group size | pair → 0, 8 or more → 1, linear | 0.15 |

`totalScore = 100 × weighted sum`, so it is in [0, 100].

Reasons for these initial weights (the context document leaves exact weights to tuning):
- Timing gets the largest weight because co-reviewing the same businesses and giving similar stars both happen naturally; posting together is the least likely by chance.
- Rating gets less than timing because real ratings are skewed to 4 and 5 stars.
- Jaccard varies little after the 0.7 cut-off (most real groups are at 1.0), so a larger weight would mostly add a constant.
- Pairs and groups sharing only the minimum 2 businesses get 0 for those components, following "pairs sharing 2 businesses can occur by chance".

The weights are a struct, so they can be changed and re-run without touching the code that uses them.

## 11. Ranking

`topKByHeap` keeps a `std::priority_queue` of at most k group indices whose top is the *lowest-ranked* group kept. Each new group replaces the top only if it ranks higher. At the end the heap is emptied and reversed (best first). Time O(G log k), extra space O(k). `rankAllBySort` (O(G log G)) gives the full order; the tests check that both agree for every k from 0 to G + 2. Ties break by lower group index, so the output is deterministic, and the printed `group_id` equals the one in `export_groups` output for the same file and minJaccard.

## 12. Results (measured, minJaccard 0.7, window 24 h)

    build/rank_groups data/reviewshield_clean.csv 10
    build/rank_groups data/synthetic_rings.csv 10

### Synthetic data (planted rings)

All 8 candidate groups score 78.0 to 89.1. Every group has a burst on every shared business; rating scores are 0.77 to 0.83.

### Real data, exploratory only

301 groups score 15.0 to 52.5 (median 31.2). No real group reaches the lowest synthetic score (78.0). The top two real groups (52.5 and 50.0) are pairs where both members reviewed one of their two shared businesses within 24 h with the same or similar stars. Groups 3 to 5 are larger groups (5 to 7 reviewers, 5 shared businesses) with no timing burst. All of these are suspicious patterns, not proof of fraud; the pairs in particular can easily be chance.

The gap between synthetic and real scores is partly by construction: the generator plants rings with tight timing and similar ratings, which are exactly what the score rewards. It is not a measured precision or recall. That evaluation (precision, recall, false positives, run time) is Phase 5.

Run time of the whole pipeline on the real file, one run, unoptimised build (`-O0`) on a Linux container: about 0.13 s. Not yet measured on the team's own machines.
