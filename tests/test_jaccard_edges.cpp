// test_jaccard_edges.cpp
// Tests for jaccardFromCounts and findEdges using small hand-made graphs.

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include "JaccardEdges.h"

static int failures = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::cerr << "FAIL line " << __LINE__ << ": " #cond "\n";            \
            ++failures;                                                          \
        }                                                                        \
    } while (0)

static Review R(const std::string &user, const std::string &biz) {
    Review r;
    r.userId = user;
    r.businessId = biz;
    return r;
}

static bool near(double x, double y) { return std::fabs(x - y) < 1e-9; }

int main() {
    // --- jaccardFromCounts ---
    CHECK(near(jaccardFromCounts(3, 3, 3), 1.0));
    CHECK(near(jaccardFromCounts(2, 3, 2), 2.0 / 3.0));
    CHECK(near(jaccardFromCounts(2, 2, 0), 0.0));
    CHECK(near(jaccardFromCounts(0, 0, 0), 0.0));

    // --- main graph ---
    // U1:B1,B2,B3  U2:B1,B2  U3:B1  U4:B1,B2,B3  U5:B9
    // IDs: U1=0 U2=1 U3=2 U4=3 U5=4
    BipartiteGraph g = buildGraph({
        R("U1", "B1"), R("U1", "B2"), R("U1", "B3"),
        R("U2", "B1"), R("U2", "B2"),
        R("U3", "B1"),
        R("U4", "B1"), R("U4", "B2"), R("U4", "B3"),
        R("U5", "B9")});

    std::vector<ReviewerEdge> e = findEdges(g, 2, 0.0);  // shared >= 2, no Jaccard cutoff
    CHECK(e.size() == 3);  // U1-U3 shares only 1 business -> no edge; U5 is alone
    if (e.size() == 3) {
        CHECK(e[0].a == 0 && e[0].b == 1 && e[0].shared == 2 && near(e[0].jaccard, 2.0 / 3.0));
        CHECK(e[1].a == 0 && e[1].b == 3 && e[1].shared == 3 && near(e[1].jaccard, 1.0));
        CHECK(e[2].a == 1 && e[2].b == 3 && e[2].shared == 2 && near(e[2].jaccard, 2.0 / 3.0));
    }

    // Stricter Jaccard cutoff keeps only the identical pair.
    std::vector<ReviewerEdge> strict = findEdges(g, 2, 0.9);
    CHECK(strict.size() == 1);
    if (strict.size() == 1) CHECK(strict[0].a == 0 && strict[0].b == 3);

    // The default cutoff (0.7) drops the two 2/3 pairs and keeps the identical pair.
    CHECK(near(kDefaultMinJaccard, 0.7));
    CHECK(findEdges(g).size() == 1);
    CHECK(findEdges(g, 2, 0.0).size() == 3);

    // Stricter shared rule keeps only the pair sharing 3.
    std::vector<ReviewerEdge> three = findEdges(g, 3, 0.0);
    CHECK(three.size() == 1);

    // minShared = 1 also links the single-shared pairs (U1-U3, U2-U3, U3-U4 added).
    CHECK(findEdges(g, 1, 0.0).size() == 6);

    // --- list order opposite to ID order must still give a < b ---
    // Q is seen first (ID 0), but P comes first in B1's reviewer list.
    BipartiteGraph h = buildGraph({R("Q", "B9"), R("P", "B1"), R("Q", "B1"), R("P", "B2"), R("Q", "B2")});
    std::vector<ReviewerEdge> he = findEdges(h, 2, 0.0);
    CHECK(he.size() == 1);
    if (he.size() == 1) {
        CHECK(he[0].a == 0 && he[0].b == 1 && he[0].shared == 2);
        CHECK(near(he[0].jaccard, 2.0 / 3.0));  // Q has 3 businesses, P has 2
    }

    // --- no overlap and empty graph ---
    CHECK(findEdges(buildGraph({R("A", "B1"), R("B", "B2")})).empty());
    CHECK(findEdges(buildGraph({})).empty());

    if (failures == 0) {
        std::cout << "All tests passed.\n";
        return 0;
    }
    std::cout << failures << " check(s) failed.\n";
    return 1;
}