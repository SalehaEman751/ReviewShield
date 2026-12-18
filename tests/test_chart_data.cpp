// test_chart_data.cpp
// Tests for the numbers behind the GUI charts and pie charts (ChartData.h).
// Run from the project root (it uses tests/data/small_ring.csv).

#include <cmath>
#include <iostream>
#include <vector>

#include "AnalysisModel.h"
#include "ChartData.h"

static int failures = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::cerr << "FAIL line " << __LINE__ << ": " #cond "\n";            \
            ++failures;                                                          \
        }                                                                        \
    } while (0)

static SuspiciousGroup groupOfSize(int size, double score) {
    SuspiciousGroup g;
    for (int i = 0; i < size; ++i) g.candidate.reviewers.push_back(i);
    g.totalScore = score;
    return g;
}

int main() {
    // histogram: equal-width bins, hi goes into the last bin, outside values clamped
    {
        const std::vector<int> h = histogram({0.0, 4.9, 5.0, 99.0, 100.0, -3.0, 250.0}, 0.0, 100.0, 20);
        CHECK(h.size() == 20);
        CHECK(h[0] == 3);   // 0, 4.9 and the clamped -3
        CHECK(h[1] == 1);   // 5
        CHECK(h[19] == 3);  // 99, 100 and the clamped 250
        int total = 0;
        for (int c : h) total += c;
        CHECK(total == 7);
        CHECK(histogram({1.0, NAN}, 0.0, 10.0, 2) == std::vector<int>({1, 0}));
        CHECK(histogram({1.0}, 0.0, 10.0, 0).empty());
        CHECK(histogram({1.0}, 5.0, 5.0, 4).empty());
        CHECK(histogram({}, 0.0, 1.0, 3) == std::vector<int>({0, 0, 0}));
    }

    // group sizes: 2..maxSize-1 exactly, maxSize and above in the last entry
    {
        const std::vector<SuspiciousGroup> gs = {groupOfSize(2, 10), groupOfSize(2, 20), groupOfSize(3, 30),
                                                 groupOfSize(8, 40), groupOfSize(12, 50)};
        const std::vector<int> c = groupSizeCounts(gs, 8);
        CHECK(c.size() == 7);  // sizes 2, 3, 4, 5, 6, 7, 8+
        CHECK(c[0] == 2 && c[1] == 1 && c[6] == 2);
        CHECK(groupSizeCounts(gs, 1).empty());
        CHECK(groupScores(gs) == std::vector<double>({10, 20, 30, 40, 50}));

        // cutoff = score of the last ranked group
        CHECK(topKCutoff(gs, {4, 3, 2}) == 30.0);
        CHECK(topKCutoff(gs, {}) == -1.0);
    }

    // score bands, bursts, stars
    {
        std::vector<SuspiciousGroup> gs = {groupOfSize(2, 10), groupOfSize(2, 40), groupOfSize(3, 59.9),
                                           groupOfSize(3, 60), groupOfSize(4, 95)};
        CHECK(scoreBandCounts(gs, {40, 60}) == std::vector<int>({1, 2, 2}));
        CHECK(scoreBandCounts(gs, {}) == std::vector<int>({5}));
        CHECK(burstGroupCount(gs) == 0);
        gs[1].burstBusinesses = 1;
        gs[4].burstBusinesses = 3;
        CHECK(burstGroupCount(gs) == 2);
        CHECK(starCounts({1.0, 5.0, 4.0, 4.4, 4.6, 0.0, 7.0, NAN}) == std::vector<int>({2, 0, 0, 2, 3}));
        CHECK(starCounts({}) == std::vector<int>({0, 0, 0, 0, 0}));
    }

    // time extent
    {
        int64_t a = 0, b = 0;
        CHECK(!timeExtent({}, a, b));
        CHECK(timeExtent({50, 10, 30}, a, b) && a == 10 && b == 50);
    }

    // on a real run: the histogram counts every group once
    {
        AnalysisModel m;
        CHECK(m.run("tests/data/small_ring.csv", DataKind::Synthetic, RunParams()));
        const std::vector<int> h = histogram(groupScores(m.groups()), 0.0, 100.0, 20);
        int total = 0;
        for (int c : h) total += c;
        CHECK(total == static_cast<int>(m.groups().size()));
        CHECK(topKCutoff(m.groups(), m.ranked()) == m.groups()[m.ranked().back()].totalScore);
        const std::vector<int> bands = scoreBandCounts(m.groups(), {40, 60});
        CHECK(bands[0] + bands[1] + bands[2] == static_cast<int>(m.groups().size()));
    }

    if (failures == 0) std::cout << "All tests passed.\n";
    return failures == 0 ? 0 : 1;
}
