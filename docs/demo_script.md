# ReviewShield demo script (about 10 minutes)

Who speaks: **S** = Saleha (first half), **W** = Warisha (second half). Swap freely: both of us must be able to explain everything.

Keep one sentence in mind the whole time: **a flagged group is a suspicious pattern, not proof of fraud.**

## Before the demo (do the day before, on the demo laptop)

- [ ] `git checkout main && git pull`, and check that `git describe --tags` shows `v1.0`.
- [ ] Build everything with the README lines (all with `-static`) into `build/`.
- [ ] Run all 10 tests. Each prints `All tests passed.`
- [ ] Open the GUI once (`./build/reviewshield_gui.exe`) to check the window appears.
- [ ] Open Git Bash in the project root, with a large font. Have the screenshots in `docs/screenshots/` ready in case the GUI fails.
- [ ] Close other windows and turn off notifications.

## 1. The problem (1 min, S)

"Fake-review campaigns are usually groups: several accounts review the same businesses, give similar stars, and post close together. ReviewShield looks only at that behaviour, never at the text, and ranks groups that look coordinated. It does not decide that anyone is guilty. Every result is a suspicious pattern, not proof of fraud."

## 2. Data (1 min, S)

- Real data: 200 Yelp businesses, 15,595 reviewers, 18,640 reviews, with no fraud labels.
- Synthetic data: our generator plants 8 rings into real businesses and writes the ground truth separately. Only the evaluation reads the ground truth.

## 3. First half: graph to candidate groups (2 min, S)

Run:

    ./build/export_groups.exe data/reviewshield_clean.csv build/demo_real

Point at the output: 732 edges and 301 candidate groups.

Explain:
- The bipartite graph uses `unordered_map` for IDs, a set of businesses per reviewer and a list of reviewers per business.
- Jaccard is computed only for pairs that share a business: about 1.7 million steps instead of about 120 million pair comparisons.
- The edge rule is at least 2 shared businesses and Jaccard ≥ 0.7. 0.7 came from the threshold sweep: the largest group drops from 946 reviewers to 8, because components chain.
- DSU finds the groups, and BFS gives the same groups (this is tested).

## 4. Second half: signals, score, ranking (2 min, W)

Run:

    ./build/rank_groups.exe data/synthetic_rings.csv 3

Point at rank 1: score 89.1, 8 reviewers, timing 1.00, and the reason line ending "not proof of fraud".

Explain:
- **Sliding window.** For each shared business, sort the members' timestamps and use two pointers to find the most reviews inside 24 hours.
- **Rating similarity** is 1 − (standard deviation of stars) / 2.
- **Score** = 0.35 timing + 0.20 rating + 0.15 Jaccard + 0.15 shared businesses + 0.15 size, times 100.
- **Top-k** uses a min-heap of size k (O(G log k)). The tests check it against a full sort.

## 5. GUI (2 min, W)

Run `./build/reviewshield_gui.exe`.

1. The real data opens on the **Overview** tab. Point at the **amber banner** ("Exploratory only: there are no fraud labels") and the disclaimer line. Then the pies: 289 of 301 groups score under 40, none reach 60, 71 % are pairs, and only 7 groups have a timing burst.
2. Open **Ranked groups** and double-click rank 1 (group 262). On the **Score** sub-tab show the gauge and the pie: timing 17.5 + rating 20 + Jaccard 15 = 52.5. On **Timeline**, the two reviews of one business about 13 hours apart (wine dots). On **Network**, the two members joined by one similarity edge (Jaccard 1.00). "Two people reviewing the same two places, once within 13 hours of each other, could easily be chance. That's why it's only a pattern."
3. Click **Load synthetic data**. Point at the **blue banner** and the Overview pies: all 8 groups score 60 or more and all have bursts. Open **Group details**, **Timeline**: for each of the 4 businesses, all 8 members posted within a few hours. On **Network**, the 8 members form a complete graph (every pair is an edge); switch to **Reviewers and businesses** to show all 32 reviews inside the window.
4. Open **Compare groups** and **How scoring works** briefly to show the weights pie.
5. Move the window slider to 1 and click **Re-run** to show that the timing score changes. Click **Defaults**, then **Re-run**.

## 6. Evaluation (1.5 min, W)

Run:

    ./build/evaluate.exe planted data/reviewshield_clean.csv data/synthetic_rings.csv data/ground_truth.csv

Point at the threshold-60 line: precision 1.000, recall 1.000, and every ring detected.

Then say the honest part:
- "No real group reaches 60, which is why precision is perfect. Our rings are easy by design: identical businesses and tight timing. When we spread ring reviews over a week, recall drops to 0.875."
- "Synthetic and real results are always reported separately. On real data we can only count what is flagged, not say whether it's fraud."

## 7. Close (0.5 min, S or W)

"The whole pipeline runs in well under a second, every step uses a data structure chosen for its cost, and the output always explains why a group was ranked. It is a tool for deciding where to look, not a verdict."

## Backup if something fails

- If the GUI does not open, show the screenshots in `docs/screenshots/`, and run `rank_groups` instead.
- If the build fails on the demo PC, use the `.exe` files from the night before. Keep a copy of `build/` on a USB stick.

## Likely viva questions

| Question | Short answer |
|---|---|
| Why not compare all reviewer pairs? | That is O(V²), about 1.2 × 10⁸ pairs. Going through each business's reviewer list only touches pairs that share something: Σ r_b², about 1.7 × 10⁶. |
| Why DSU and BFS? | DSU (path halving, union by size) is near-linear and simple. BFS is an independent check, and the tests require identical groups. |
| What is "chaining"? | Components join A–C through B even if A and C share nothing. A higher minJaccard reduces it. 0.7 gave a largest group of 8 instead of 946. |
| Why 24 hours? | The generator plants rings within 6 h, so 24 h leaves margin. It's a parameter: at 6 h, 3 real groups have a burst; at 1 week, 17 do. |
| Why a min-heap instead of sorting? | Top-k in O(G log k) time and O(k) memory, against O(G log G) for a full sort. With 301 groups both are instant, but the heap scales. |
| How did you choose the weights? | From the principles in our plan: timing weighs most because it is least likely by chance. They're initial values, not fitted, and this is a stated limitation. |
| Is precision 1.0 believable? | Only for these rings. It comes from the gap between real scores (≤ 52.5) and ring scores (≥ 74). Harder rings lower recall. Real campaigns could look different. |
| Can you say any real group is fake? | No. There are no labels. A high score is a suspicious pattern, not proof of fraud. |
| What would you improve? | Rings with partial overlap, weights fitted on labelled data (YelpNYC), a window that adapts to each business's review rate, and partial-membership groups instead of plain components. |
| Complexity of the sliding window? | O(m log m) for the sort plus O(m) for the two-pointer pass, per business, where m is the number of group members who reviewed it. |
