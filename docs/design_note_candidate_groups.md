# Design note: candidate groups (first half of ReviewShield)

Author: Saleha Eman. For: Warisha Irshad (second half: timing, rating similarity, scoring, evaluation, GUI).

A candidate group is a **suspicious pattern, not proof of fraud**. Natural co-reviewing happens, and the data has no fraud labels.

## 1. Pipeline and files

1. **Load** (`CsvLoader.h`, `src/csv_loader.cpp`): CSV to `vector<Review>`. Bad rows are skipped and counted.
2. **ID mapping and graph** (`BipartiteGraph.h`, `src/bipartite_graph.cpp`):
   - `IdMap`: `unordered_map<string,int>` plus a reverse `vector<string>`. Reviewers and businesses have separate ID spaces.
   - `reviewerBusinesses`: `vector<set<int>>` (a reviewer never counts a business twice).
   - `businessReviewers`: `vector<vector<int>>`.
3. **Edges** (`JaccardEdges.h`, `src/jaccard_edges.cpp`): `findEdges(graph, minShared = 2, minJaccard = kDefaultMinJaccard = 0.7)`.
4. **Candidate groups** (`CandidateGroups.h`, `src/candidate_groups.cpp`): connected components of the edge graph, found two independent ways (DSU and BFS). They give identical output; the tests and the real-data runs check this.
5. **Export** (`src/export_groups_main.cpp`): writes the two CSV files described in section 4.

The pipeline never reads `ground_truth.csv`. Only evaluation code may.

## 2. Algorithms and complexity

Notation: N reviews, V reviewers, B businesses, E edges, r_b reviewers of business b, d the number of businesses of one reviewer.

| Step | Method | Time | Space |
|---|---|---|---|
| Load | one pass over the file | O(N) | O(N) |
| Graph | hash lookups + set insert | O(N log d) | O(N) |
| Edges | for each business, count shared businesses only for reviewers listed under it (hash map keyed by the packed pair); keep pairs with count >= 2, then compute Jaccard = shared / (deg a + deg b - shared) | O(sum of r_b^2) loop steps, hash updates only for reviewers with degree >= 2 | O(distinct pairs seen) |
| Groups (DSU) | path halving + union by size | O(E * alpha(V)) + O(V) | O(V) |
| Groups (BFS) | queue over edge adjacency lists | O(V + E) | O(V + E) |
| Assemble groups | sort members, sort groups, count businesses per group | O(V log V) plus the sum of member degrees times log B | O(V + E) |

All-pairs comparison would need about V^2 / 2 comparisons. Reaching pairs through shared businesses avoids that. On the real data, sum of r_b^2 is roughly 200 x 93^2 (about 1.7 million), an estimate from average degree, not a measurement. No execution-time measurements have been taken yet; they belong in the evaluation phase.

## 3. Parameters and the threshold decision

- **Edge rule (approved in the context document):** at least 2 shared businesses.
- **minJaccard:** default 0.7, still a parameter of `findEdges`; 0.0 and 0.9 work. The sweep (`src/threshold_sweep_main.cpp`, real and synthetic run separately) gave:

| Real data minJaccard | Edges | Groups | Reviewers in groups | Largest group |
|---|---|---|---|---|
| 0.0 | 7,356 | 54 | 1,664 | 946 |
| 0.5 | 2,960 | 159 | 1,460 | 256 |
| 0.7 | 732 | 301 | 766 | 8 |
| 0.9 | 689 | 281 | 708 | 8 |

Synthetic data gave 111 edges and 8 groups (sizes 4 to 8, 45 reviewers) at every threshold.

**Why 0.7:** plain connected components "chain": A-B and B-C linked puts A and C together although they share nothing. At 0.0 and 0.5 this produces giant groups (up to 946 reviewers) that are not coordinated rings. At 0.7 the largest group is 8.

**Caveats (state these in the report):**
- Every planted synthetic edge has Jaccard 1.0, so synthetic data cannot tell 0.5, 0.7 and 0.9 apart. The threshold was chosen from the real-data group-size distribution, not from synthetic recall.
- Planted rings use identical business sets, which is a simplification; real coordinated groups may overlap less.
- Many small real groups (mostly pairs sharing the same 2 businesses) are probably natural co-reviewing.
- Chaining is reduced at 0.7, not eliminated in principle.

## 4. Handoff output files

Written by `export_groups` (IDs are the original strings; ';' separates list items):

- `<prefix>_groups.csv`: `group_id, size, avg_jaccard, num_shared_businesses, reviewer_ids, shared_business_ids`
  - Groups are sorted by size (largest first), then by smallest reviewer ID, and `group_id` counts from 1 in that order.
  - `shared_business_ids` = businesses reviewed by at least 2 members of the group.
  - `avg_jaccard` = mean Jaccard over the edges inside the group.
- `<prefix>_edges.csv`: `group_id, reviewer_a, reviewer_b, shared_businesses, jaccard` (one row per reviewer pair inside a group).

Run (from the project root, real and synthetic separately):

    build\export_groups.exe data\reviewshield_clean.csv data\candidate_groups_real
    build\export_groups.exe data\synthetic_rings.csv data\candidate_groups_synthetic

An optional third argument sets minJaccard (for example 0.9).

## 5. What is left for the second half

- Per-business sliding window on timestamps (`Review.timestamp` is seconds since epoch, UTC) and rating similarity per group. These need the original reviews; groups only hold reviewer and business IDs, so look reviews up by (reviewer, business).
- `SuspiciousGroup` is not created yet; its design is yours.
- Suggested scoring inputs already available: group size, number of shared businesses, avg Jaccard.
- Evaluation: use `data/ground_truth.csv` only in the evaluation code, never in detection.

## 6. Tests

`tests/test_bipartite_graph.cpp`, `tests/test_jaccard_edges.cpp` (includes the default-threshold check), `tests/test_candidate_groups.cpp` (DSU vs BFS agreement, edge cases).