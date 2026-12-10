// test_scoring.cpp
// Tests for the score components, computeScore, buildReason and top-k ranking
// (min-heap compared against a full sort).

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include "Scoring.h"

static int failures = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::cerr << "FAIL line " << __LINE__ << ": " #cond "\n";            \
            ++failures;                                                          \
        }                                                                        \
    } while (0)

static bool near(double x, double y) { return std::fabs(x - y) < 1e-9; }
static bool contains(const std::string &s, const std::string &part) { return s.find(part) != std::string::npos; }

// A group with `size` reviewers and `shared` shared businesses.
static SuspiciousGroup G(int size, int shared, double jaccard, double timing, double rating, int bursts = 0) {
    SuspiciousGroup g;
    for (int i = 0; i < size; ++i) g.candidate.reviewers.push_back(i);
    for (int b = 0; b < shared; ++b) g.candidate.sharedBusinesses.push_back(b);
    g.candidate.avgJaccard = jaccard;
    g.timingScore = timing;
    g.ratingScore = rating;
    g.burstBusinesses = bursts;
    g.windowSeconds = 24 * 3600;
    return g;
}

int main() {
    // --- components ---
    CHECK(near(sharedComponent(0), 0.0) && near(sharedComponent(2), 0.0));
    CHECK(near(sharedComponent(4), 0.5) && near(sharedComponent(6), 1.0) && near(sharedComponent(20), 1.0));
    CHECK(near(sizeComponent(2), 0.0) && near(sizeComponent(5), 0.5));
    CHECK(near(sizeComponent(8), 1.0) && near(sizeComponent(15), 1.0));

    // --- weights add up to 1 ---
    ScoreWeights w;
    CHECK(near(w.timing + w.rating + w.jaccard + w.shared + w.size, 1.0));

    // --- computeScore ---
    CHECK(near(computeScore(G(2, 2, 0.0, 0.0, 0.0)), 0.0));       // weakest possible
    CHECK(near(computeScore(G(8, 6, 1.0, 1.0, 1.0)), 100.0));     // strongest possible
    CHECK(near(computeScore(G(2, 2, 1.0, 0.0, 1.0)), 35.0));      // jaccard .15 + rating .20
    CHECK(near(computeScore(G(5, 4, 1.0, 0.5, 0.5)), 100.0 * (0.35 * 0.5 + 0.20 * 0.5 + 0.15 + 0.15 * 0.5 + 0.15 * 0.5)));
    ScoreWeights onlyTiming{1.0, 0.0, 0.0, 0.0, 0.0};
    CHECK(near(computeScore(G(3, 3, 1.0, 0.4, 1.0), onlyTiming), 40.0));
    // timing raises the score, everything else equal
    CHECK(computeScore(G(4, 3, 1.0, 1.0, 0.8)) > computeScore(G(4, 3, 1.0, 0.0, 0.8)));

    // --- buildReason ---
    std::string r1 = buildReason(G(5, 3, 1.0, 1.0, 1.0, 3));
    CHECK(contains(r1, "5 reviewers share 3 businesses"));
    CHECK(contains(r1, "within 24 h of each other on 3 of 3"));
    CHECK(contains(r1, "identical ratings"));
    CHECK(contains(r1, "Suspicious pattern, not proof of fraud."));
    CHECK(!contains(r1, "fraud confirmed"));
    std::string r2 = buildReason(G(2, 2, 1.0, 0.0, 0.3));
    CHECK(contains(r2, "No two members posted within 24 h"));
    CHECK(contains(r2, "differ noticeably"));
    CHECK(contains(r2, "not proof of fraud"));

    // --- scoreAll ---
    std::vector<SuspiciousGroup> gs = {G(2, 2, 1.0, 0.0, 1.0), G(8, 6, 1.0, 1.0, 1.0, 6), G(3, 2, 0.8, 0.5, 0.6, 1),
                                       G(2, 2, 1.0, 0.0, 1.0), G(4, 4, 0.9, 1.0, 0.7, 4), G(2, 3, 0.7, 0.0, 0.2)};
    scoreAll(gs);
    for (const SuspiciousGroup &g : gs) CHECK(!g.reason.empty() && g.totalScore >= 0.0 && g.totalScore <= 100.0);

    // --- ranking: heap agrees with full sort for every k ---
    std::vector<size_t> all = rankAllBySort(gs);
    CHECK(all.size() == gs.size());
    CHECK(all.front() == 1);  // the strongest group
    for (size_t i = 1; i < all.size(); ++i) CHECK(gs[all[i - 1]].totalScore >= gs[all[i]].totalScore);
    // groups 0 and 3 tie; the earlier one ranks first
    size_t pos0 = 0, pos3 = 0;
    for (size_t i = 0; i < all.size(); ++i) {
        if (all[i] == 0) pos0 = i;
        if (all[i] == 3) pos3 = i;
    }
    CHECK(pos0 + 1 == pos3);
    for (size_t k = 0; k <= gs.size() + 2; ++k) {
        std::vector<size_t> top = topKByHeap(gs, k);
        std::vector<size_t> expect(all.begin(), all.begin() + static_cast<long>(std::min(k, all.size())));
        CHECK(top == expect);
    }

    // --- edge cases ---
    CHECK(topKByHeap({}, 5).empty());
    CHECK(rankAllBySort({}).empty());

    if (failures == 0) {
        std::cout << "All tests passed.\n";
        return 0;
    }
    std::cout << failures << " check(s) failed.\n";
    return 1;
}
