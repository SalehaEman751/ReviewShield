// test_edge_cases.cpp
// End-to-end edge cases for the whole pipeline: unusual files, degenerate
// groups, boundary settings, ties and repeat runs. Uses AnalysisModel (the same
// path as the GUI) plus the lower-level functions.
// Run from the project root (it uses tests/data/edge_*.csv).

#include <cmath>
#include <iostream>
#include <set>
#include <string>
#include <vector>

#include "AnalysisModel.h"
#include "CandidateGroups.h"
#include "CsvLoader.h"
#include "Evaluation.h"

static int failures = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::cerr << "FAIL line " << __LINE__ << ": " #cond "\n";            \
            ++failures;                                                          \
        }                                                                        \
    } while (0)

static bool near(double x, double y) { return std::fabs(x - y) < 1e-9; }

static Review R(const std::string &user, const std::string &biz, double stars, int64_t t) {
    Review r;
    r.userId = user;
    r.businessId = biz;
    r.stars = stars;
    r.timestamp = t;
    return r;
}

static bool sane(const SuspiciousGroup &g) {
    return std::isfinite(g.totalScore) && g.totalScore >= 0.0 && g.totalScore <= 100.0 + 1e-9 &&
           g.timingScore >= 0.0 && g.timingScore <= 1.0 && g.ratingScore >= 0.0 && g.ratingScore <= 1.0;
}

int main() {
    RunParams defaults;

    // --- 1. files with no usable data: loads fine, no groups, nothing ranked ---
    for (const char *path : {"tests/data/edge_header_only.csv", "tests/data/edge_empty.csv",
                             "tests/data/edge_all_bad.csv"}) {
        AnalysisModel m;
        CHECK(m.run(path, DataKind::Other, defaults));
        CHECK(m.groups().empty() && m.ranked().empty());
        CHECK(m.reviewerCount() == 0 && m.edgeCount() == 0);
    }
    {
        LoadResult lr = loadReviews("tests/data/edge_all_bad.csv");
        CHECK(lr.rowsRead == 5 && lr.rowsSkipped == 5);  // bad stars, bad date, empty user, short row, quoted
    }

    // --- 2. Windows line endings + UTF-8 BOM + trailing blank line ---
    {
        AnalysisModel m;
        CHECK(m.run("tests/data/edge_crlf_bom.csv", DataKind::Other, defaults));
        CHECK(m.rowsRead() == 4 && m.rowsSkipped() == 0);
        CHECK(m.groups().size() == 1);
        if (m.groups().size() == 1) {
            const SuspiciousGroup &g = m.groups()[0];
            CHECK(g.burstBusinesses == 2);                  // same second on X1, 1 h apart on X2
            CHECK(near(g.ratingScore, 1.0));               // identical stars
            CHECK(m.reviewerName(g.candidate.reviewers[0]) == "A");  // no BOM or \r in IDs
        }
    }

    // --- 3. a large clique: 10 reviewers, same 3 businesses, same time ---
    {
        AnalysisModel m;
        CHECK(m.run("tests/data/edge_clique.csv", DataKind::Other, defaults));
        CHECK(m.edgeCount() == 45);  // 10 choose 2
        CHECK(m.groups().size() == 1);
        if (m.groups().size() == 1) {
            const SuspiciousGroup &g = m.groups()[0];
            CHECK(g.candidate.reviewers.size() == 10);
            CHECK(near(sizeComponent(10), 1.0));  // size component is capped
            CHECK(sane(g));
            // shared component for 3 businesses is 0.25; everything else at maximum
            CHECK(near(g.totalScore, 100.0 * (0.35 + 0.20 + 0.15 + 0.15 * 0.25 + 0.15)));
        }
        // zero-width window: identical timestamps still count as a burst
        RunParams zero = defaults;
        zero.windowHours = 0.0;
        CHECK(m.run("tests/data/edge_clique.csv", DataKind::Other, zero));
        CHECK(m.groups().size() == 1 && m.groups()[0].burstBusinesses == 3);
    }

    // --- 4. duplicate (reviewer, business) rows: graph counts the pair once,
    //        signals use the latest review ---
    {
        LoadResult lr = loadReviews("tests/data/edge_duplicates.csv");
        BipartiteGraph g = buildGraph(lr.reviews);
        CHECK(g.edgeCount == 4 && g.duplicatePairsIgnored == 1);
        AnalysisModel m;
        CHECK(m.run("tests/data/edge_duplicates.csv", DataKind::Other, defaults));
        CHECK(m.groups().size() == 1);
        if (m.groups().size() == 1) {
            // A's 2019 one-star review is replaced by the 2020 five-star one
            CHECK(near(m.groups()[0].ratingScore, 1.0));
            CHECK(m.groups()[0].burstBusinesses == 2);
            std::vector<MemberReview> mr = m.memberReviews(0, m.groups()[0].candidate.sharedBusinesses[0]);
            CHECK(mr.size() == 2 && mr[0].date == "2020-01-01 10:00:00");
        }
    }

    // --- 5. chaining: A-B and B-C linked, A and C share nothing ---
    {
        const int64_t T = 1600000000;
        std::vector<Review> rv = {R("A", "P1", 5, T), R("A", "P2", 5, T),
                                  R("B", "P1", 5, T), R("B", "P2", 5, T), R("B", "Q1", 1, T), R("B", "Q2", 1, T),
                                  R("C", "Q1", 1, T), R("C", "Q2", 1, T)};
        BipartiteGraph g = buildGraph(rv);
        std::vector<CandidateGroup> groups = findCandidateGroups(g, findEdges(g, 2, 0.0));
        CHECK(groups.size() == 1 && groups[0].reviewers.size() == 3);
        // at the default 0.7 the 2/4 links are dropped: no group at all
        CHECK(findCandidateGroups(g, findEdges(g, 2, kDefaultMinJaccard)).empty());
        ReviewIndex idx(g, rv);
        SuspiciousGroup s = computeSignals(groups[0], idx);
        CHECK(s.businesses.size() == 4);
        for (const BusinessSignal &b : s.businesses) CHECK(b.reviewCount == 2);
        CHECK(sane(s));
    }

    // --- 6. minJaccard boundaries and top k larger than the number of groups ---
    {
        AnalysisModel m;
        RunParams p = defaults;
        p.minJaccard = 1.0;  // only identical business sets
        CHECK(m.run("tests/data/small_ring.csv", DataKind::Other, p));
        CHECK(m.groups().size() == 2);
        p.minJaccard = 0.0;
        p.topK = 500;
        CHECK(m.run("tests/data/small_ring.csv", DataKind::Other, p));
        CHECK(m.ranked().size() == m.groups().size());
        RunParams bad = defaults;
        bad.minJaccard = 1.5;
        CHECK(!m.run("tests/data/small_ring.csv", DataKind::Other, bad));
        bad = defaults;
        bad.windowHours = -1;
        CHECK(!m.run("tests/data/small_ring.csv", DataKind::Other, bad));
        bad.windowHours = 1e30;  // would overflow when converted to seconds
        CHECK(!m.run("tests/data/small_ring.csv", DataKind::Other, bad));
        bad.windowHours = std::nan("");
        CHECK(!m.run("tests/data/small_ring.csv", DataKind::Other, bad));
    }

    // --- 7. ties: equal scores keep group_id order, and repeat runs are identical ---
    {
        AnalysisModel a, b;
        CHECK(a.run("data/synthetic_rings.csv", DataKind::Synthetic, defaults));
        CHECK(b.run("data/synthetic_rings.csv", DataKind::Synthetic, defaults));
        CHECK(a.ranked() == b.ranked());
        CHECK(a.groups().size() == 8);
        for (size_t i = 0; i < a.groups().size(); ++i) CHECK(near(a.groups()[i].totalScore, b.groups()[i].totalScore));

        std::vector<SuspiciousGroup> tied(5);
        for (SuspiciousGroup &g : tied) g.totalScore = 42.0;
        CHECK((topKByHeap(tied, 3) == std::vector<size_t>{0, 1, 2}));
        CHECK((rankAllBySort(tied) == std::vector<size_t>{0, 1, 2, 3, 4}));
    }

    // --- 8. real data: every score is finite and in range, DSU and BFS agree ---
    {
        AnalysisModel m;
        CHECK(m.run("data/reviewshield_clean.csv", DataKind::Real, defaults));
        CHECK(m.groups().size() == 301);
        for (const SuspiciousGroup &g : m.groups()) CHECK(sane(g));
        for (const SuspiciousGroup &g : m.groups())
            CHECK(g.reason.find("not proof of fraud") != std::string::npos);
        LoadResult lr = loadReviews("data/reviewshield_clean.csv");
        BipartiteGraph g = buildGraph(lr.reviews);
        std::vector<ReviewerEdge> edges = findEdges(g, 2, kDefaultMinJaccard);
        std::vector<CandidateGroup> dsu = findCandidateGroups(g, edges), bfs = findCandidateGroupsBfs(g, edges);
        CHECK(dsu.size() == bfs.size());
        for (size_t i = 0; i < dsu.size() && i < bfs.size(); ++i) CHECK(dsu[i].reviewers == bfs[i].reviewers);
    }

    // --- 9. evaluation edge cases: rings whose members are not in the data ---
    {
        PlantedRing ghost;
        ghost.ringId = "RING_X";
        ghost.reviewers = {"NOBODY_1", "NOBODY_2"};
        EvalResult e = evaluateGroups({{"A", "B"}}, {ghost});
        CHECK(e.ringsDetected == 0 && near(e.recall, 0.0) && e.memberFalseNeg == 2);
    }

    if (failures == 0) {
        std::cout << "All tests passed.\n";
        return 0;
    }
    std::cout << failures << " check(s) failed.\n";
    return 1;
}
