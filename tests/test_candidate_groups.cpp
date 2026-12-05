// test_candidate_groups.cpp
// Tests for DisjointSet, findCandidateGroups (DSU) and findCandidateGroupsBfs.

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include "CandidateGroups.h"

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

static bool sameGroups(const std::vector<CandidateGroup> &x, const std::vector<CandidateGroup> &y) {
    if (x.size() != y.size()) return false;
    for (size_t i = 0; i < x.size(); ++i)
        if (x[i].reviewers != y[i].reviewers || x[i].sharedBusinesses != y[i].sharedBusinesses ||
            !near(x[i].avgJaccard, y[i].avgJaccard))
            return false;
    return true;
}

int main() {
    // --- DisjointSet ---
    DisjointSet ds(5);
    CHECK(ds.find(0) != ds.find(1));
    CHECK(ds.unite(0, 1));
    CHECK(!ds.unite(1, 0));  // already together
    CHECK(ds.unite(1, 2));
    CHECK(ds.find(0) == ds.find(2));
    CHECK(ds.sizeOf(2) == 3);
    CHECK(ds.sizeOf(4) == 1);
    CHECK(ds.find(3) != ds.find(0));

    // --- graph ---
    // IDs: A=0 B=1 C=2 D=3 E=4 F=5 G=6 ; businesses X1=0 X2=1 Y1=2 Y2=3 Z1=4 Z2=5 W1=6
    // A-B share X1,X2 (Jaccard 2/4); B-C share Y1,Y2 (2/4); A and C share nothing,
    // so A, B, C form ONE group through B. D-E identical (Jaccard 1). F, G share 1 -> no edge.
    BipartiteGraph g = buildGraph({
        R("A", "X1"), R("A", "X2"),
        R("B", "X1"), R("B", "X2"), R("B", "Y1"), R("B", "Y2"),
        R("C", "Y1"), R("C", "Y2"),
        R("D", "Z1"), R("D", "Z2"),
        R("E", "Z1"), R("E", "Z2"),
        R("F", "W1"), R("G", "W1")});
    std::vector<ReviewerEdge> edges = findEdges(g, 2, 0.0);
    CHECK(edges.size() == 3);

    std::vector<CandidateGroup> dsu = findCandidateGroups(g, edges);
    std::vector<CandidateGroup> bfs = findCandidateGroupsBfs(g, edges);
    CHECK(dsu.size() == 2);
    CHECK(sameGroups(dsu, bfs));  // both methods agree

    if (dsu.size() == 2) {
        CHECK((dsu[0].reviewers == std::vector<int>{0, 1, 2}));
        CHECK((dsu[0].sharedBusinesses == std::vector<int>{0, 1, 2, 3}));
        CHECK(near(dsu[0].avgJaccard, 0.5));
        CHECK((dsu[1].reviewers == std::vector<int>{3, 4}));
        CHECK((dsu[1].sharedBusinesses == std::vector<int>{4, 5}));
        CHECK(near(dsu[1].avgJaccard, 1.0));
    }

    // --- edge cases ---
    CHECK(findCandidateGroups(g, {}).empty());
    CHECK(findCandidateGroupsBfs(g, {}).empty());
    CHECK(findCandidateGroups(buildGraph({}), {}).empty());

    if (failures == 0) {
        std::cout << "All tests passed.\n";
        return 0;
    }
    std::cout << failures << " check(s) failed.\n";
    return 1;
}