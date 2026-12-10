// test_evaluation.cpp
// Tests for loadGroundTruth, setJaccard, evaluateGroups and flagByScore.
// Run from the project root (it uses tests/data/small_truth.csv).

#include <cmath>
#include <iostream>
#include <set>
#include <string>
#include <vector>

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

using Names = std::set<std::string>;

static PlantedRing ring(const std::string &id, const Names &members) {
    PlantedRing r;
    r.ringId = id;
    r.reviewers = members;
    return r;
}

int main() {
    // --- loadGroundTruth ---
    GroundTruthLoad gt = loadGroundTruth("tests/data/small_truth.csv");
    CHECK(gt.opened);
    CHECK(gt.rowsRead == 8);     // blank line not counted
    CHECK(gt.rowsSkipped == 2);  // "BAD,S9" and the empty ring_id
    CHECK(gt.rings.size() == 2);
    if (gt.rings.size() == 2) {
        CHECK(gt.rings[0].ringId == "RING_01");
        CHECK((gt.rings[0].reviewers == Names{"S1", "S2"}));
        CHECK((gt.rings[0].businesses == Names{"B1", "B2"}));
        CHECK((gt.rings[1].reviewers == Names{"S3", "S4"}));
    }
    CHECK(!loadGroundTruth("tests/data/does_not_exist.csv").opened);

    // --- setJaccard ---
    CHECK(near(setJaccard({}, {}), 0.0));
    CHECK(near(setJaccard({"a", "b"}, {"a", "b"}), 1.0));
    CHECK(near(setJaccard({"a", "b"}, {"b", "c"}), 1.0 / 3.0));
    CHECK(near(setJaccard({"a"}, {"b"}), 0.0));

    std::vector<PlantedRing> rings = {ring("R1", {"a", "b", "c", "d"}), ring("R2", {"x", "y", "z"})};

    // --- perfect detection ---
    EvalResult e = evaluateGroups({{"a", "b", "c", "d"}, {"x", "y", "z"}}, rings);
    CHECK(e.flagged == 2 && e.flaggedMatching == 2 && e.ringsDetected == 2);
    CHECK(near(e.precision, 1.0) && near(e.recall, 1.0) && near(e.f1, 1.0));
    CHECK(e.memberTruePos == 7 && e.memberFalsePos == 0 && e.memberFalseNeg == 0);

    // --- one partial match, one false positive, one ring missed ---
    // {a,b,c,q}: overlap with R1 = 3/5 = 0.6 -> match. {p,q}: no ring. R2 missed.
    e = evaluateGroups({{"a", "b", "c", "q"}, {"p", "q"}}, rings);
    CHECK(e.flagged == 2 && e.flaggedMatching == 1);
    CHECK(near(e.precision, 0.5) && near(e.recall, 0.5) && near(e.f1, 0.5));
    CHECK(e.memberTruePos == 3);   // a, b, c
    CHECK(e.memberFalsePos == 2);  // p, q (q counted once)
    CHECK(e.memberFalseNeg == 4);  // d, x, y, z
    CHECK(near(e.memberPrecision, 3.0 / 5.0) && near(e.memberRecall, 3.0 / 7.0));

    // --- overlap below 0.5 does not match; a stricter rule changes the answer ---
    e = evaluateGroups({{"a", "b", "p", "q"}}, rings);  // 2/6 with R1
    CHECK(e.flaggedMatching == 0 && e.ringsDetected == 0);
    e = evaluateGroups({{"a", "b", "c", "q"}}, rings, 0.7);  // 0.6 < 0.7
    CHECK(e.flaggedMatching == 0);

    // --- two flagged groups hitting the same ring: ring counted once ---
    e = evaluateGroups({{"a", "b", "c"}, {"b", "c", "d"}}, rings);
    CHECK(e.flaggedMatching == 2 && e.ringsDetected == 1 && near(e.recall, 0.5));

    // --- nothing flagged / no rings ---
    e = evaluateGroups({}, rings);
    CHECK(e.flagged == 0 && near(e.precision, 0.0) && near(e.recall, 0.0) && near(e.f1, 0.0));
    CHECK(e.memberFalseNeg == 7);
    e = evaluateGroups({{"p", "q"}}, {});
    CHECK(e.rings == 0 && e.flaggedMatching == 0 && e.memberFalsePos == 2);

    // --- flagByScore ---
    std::vector<SuspiciousGroup> gs(4);
    gs[0].totalScore = 59.99;
    gs[1].totalScore = 60.0;  // boundary is inclusive
    gs[2].totalScore = 85.0;
    gs[3].totalScore = 10.0;
    CHECK((flagByScore(gs, kDefaultFlagScore) == std::vector<size_t>{1, 2}));
    CHECK(flagByScore(gs, 101.0).empty());
    CHECK(flagByScore(gs, 0.0).size() == 4);

    if (failures == 0) {
        std::cout << "All tests passed.\n";
        return 0;
    }
    std::cout << failures << " check(s) failed.\n";
    return 1;
}
