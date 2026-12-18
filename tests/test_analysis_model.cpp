// test_analysis_model.cpp
// Tests for AnalysisModel (the GUI's data side) and scoreParts.
// Run from the project root (it uses tests/data/small_ring.csv).

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include "AnalysisModel.h"

static int failures = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::cerr << "FAIL line " << __LINE__ << ": " #cond "\n";            \
            ++failures;                                                          \
        }                                                                        \
    } while (0)

static bool near(double x, double y) { return std::fabs(x - y) < 1e-9; }

int main() {
    // small_ring.csv: A, B, C review X1 and X2 (X1 within 3.5 h, X2: A and B
    // 45 min apart, C 10 days later). D, E review Z1, Z2 years apart with
    // opposite stars. F has one review.
    AnalysisModel m;
    RunParams p;
    CHECK(m.run("tests/data/small_ring.csv", DataKind::Synthetic, p));
    CHECK(m.loaded() && m.error().empty());
    CHECK(m.kind() == DataKind::Synthetic);
    CHECK(m.rowsRead() == 11 && m.rowsSkipped() == 0);
    CHECK(m.reviewerCount() == 6 && m.businessCount() == 4);
    CHECK(m.groups().size() == 2);
    CHECK(m.ranked().size() == 2);

    if (m.groups().size() == 2 && m.ranked().size() == 2) {
        // the ring ranks first
        const size_t top = m.ranked()[0];
        const SuspiciousGroup &g = m.groups()[top];
        CHECK(g.candidate.reviewers.size() == 3);
        CHECK(g.burstBusinesses == 2);
        CHECK(m.groups()[m.ranked()[0]].totalScore >= m.groups()[m.ranked()[1]].totalScore);
        CHECK(g.reason.find("not proof of fraud") != std::string::npos);

        // score parts add up to the total
        ScoreParts sp = scoreParts(g);
        CHECK(near(sp.total(), g.totalScore));
        CHECK(near(sp.shared, 0.0));  // only 2 shared businesses
        CHECK(near(sp.size, 100.0 * 0.15 * (1.0 / 6.0)));

        // detail: member reviews of X1, oldest first
        const int x1 = g.candidate.sharedBusinesses[0];
        CHECK(m.businessName(x1) == "X1");
        std::vector<MemberReview> mr = m.memberReviews(top, x1);
        CHECK(mr.size() == 3);
        if (mr.size() == 3) {
            CHECK(mr[0].reviewer == "A" && mr[0].date == "2020-03-01 10:00:00" && near(mr[0].stars, 5.0));
            CHECK(mr[2].reviewer == "C" && near(mr[2].stars, 4.0));
            CHECK(mr[0].timestamp <= mr[1].timestamp && mr[1].timestamp <= mr[2].timestamp);
        }
        CHECK(m.memberReviews(99, x1).empty());  // bad group index

        // network view: A, B, C each share X1 and X2 -> 3 pairs, Jaccard 1
        const std::vector<ReviewerEdge> pairs = m.memberPairs(top);
        CHECK(pairs.size() == 3);
        for (const ReviewerEdge &e : pairs) CHECK(e.shared == 2 && near(e.jaccard, 1.0) && e.a != e.b);
        CHECK(m.memberPairs(99).empty());
    }

    // top k limits the table
    p.topK = 1;
    CHECK(m.run("tests/data/small_ring.csv", DataKind::Other, p));
    CHECK(m.ranked().size() == 1 && m.groups().size() == 2);

    // a window wide enough turns the D-E pair into a burst too
    p.topK = 50;
    p.windowHours = 24.0 * 365 * 3;
    CHECK(m.run("tests/data/small_ring.csv", DataKind::Other, p));
    for (const SuspiciousGroup &g : m.groups()) CHECK(g.burstBusinesses == 2);

    // failures clear old results
    CHECK(!m.run("tests/data/does_not_exist.csv", DataKind::Real, RunParams()));
    CHECK(!m.loaded() && !m.error().empty() && m.groups().empty() && m.ranked().empty());
    RunParams bad;
    bad.topK = 0;
    CHECK(!m.run("tests/data/small_ring.csv", DataKind::Real, bad));
    CHECK(!m.loaded());

    // labels
    CHECK(std::string(dataKindLabel(DataKind::Real)) == "REAL");
    CHECK(std::string(dataKindLabel(DataKind::Synthetic)) == "SYNTHETIC");
    CHECK(std::string(dataKindBanner(DataKind::Real)).find("no fraud labels") != std::string::npos);

    if (failures == 0) {
        std::cout << "All tests passed.\n";
        return 0;
    }
    std::cout << failures << " check(s) failed.\n";
    return 1;
}
