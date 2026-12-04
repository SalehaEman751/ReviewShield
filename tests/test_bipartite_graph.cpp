// test_bipartite_graph.cpp
// Tests for IdMap, buildGraph and computeStats, using small hand-made reviews.
// No CSV files are read.

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include "BipartiteGraph.h"

static int failures = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::cerr << "FAIL line " << __LINE__ << ": " #cond "\n";            \
            ++failures;                                                          \
        }                                                                        \
    } while (0)

static Review makeReview(const std::string &user, const std::string &biz) {
    Review r;
    r.userId = user;
    r.businessId = biz;
    return r;
}

int main() {
    // --- IdMap ---
    IdMap m;
    CHECK(m.size() == 0);
    CHECK(m.getOrAdd("A") == 0);
    CHECK(m.getOrAdd("B") == 1);
    CHECK(m.getOrAdd("A") == 0);  // repeat gives the same ID
    CHECK(m.size() == 2);
    CHECK(m.find("B") == 1);
    CHECK(m.find("Z") == -1);     // unknown name
    CHECK(m.name(1) == "B");      // integer -> string

    // --- small graph, including one repeated pair ---
    // U1: B1, B2 | U2: B1, B2 | U3: B1 | U1-B1 repeated once
    std::vector<Review> reviews = {
        makeReview("U1", "B1"), makeReview("U1", "B2"),
        makeReview("U2", "B1"), makeReview("U2", "B2"),
        makeReview("U3", "B1"), makeReview("U1", "B1"),
    };
    BipartiteGraph g = buildGraph(reviews);

    CHECK(g.reviewers.size() == 3);
    CHECK(g.businesses.size() == 2);
    CHECK(g.edgeCount == 5);
    CHECK(g.duplicatePairsIgnored == 1);

    // IDs are assigned in first-seen order: U1=0, U2=1, U3=2; B1=0, B2=1
    CHECK(g.reviewers.find("U3") == 2);
    CHECK(g.businesses.find("B2") == 1);

    if (g.reviewerBusinesses.size() == 3 && g.businessReviewers.size() == 2) {
        CHECK(g.reviewerBusinesses[0].size() == 2);  // U1 counted once per business
        CHECK(g.reviewerBusinesses[2].size() == 1);  // U3
        CHECK(g.businessReviewers[0].size() == 3);   // B1 has U1, U2, U3 (U1 not twice)
        CHECK(g.businessReviewers[1].size() == 2);   // B2 has U1, U2
    } else {
        CHECK(false);  // adjacency lists have the wrong size
    }

    // --- statistics ---
    GraphStats st = computeStats(g);
    CHECK(st.reviewerCount == 3);
    CHECK(st.businessCount == 2);
    CHECK(st.edgeCount == 5);
    CHECK(st.reviewerDegrees.minDegree == 1);
    CHECK(st.reviewerDegrees.maxDegree == 2);
    CHECK(std::fabs(st.reviewerDegrees.avgDegree - 5.0 / 3.0) < 1e-9);
    CHECK(st.reviewerDegrees.distribution.size() == 2);
    CHECK(st.reviewerDegrees.distribution.at(1) == 1);
    CHECK(st.reviewerDegrees.distribution.at(2) == 2);
    CHECK(st.businessDegrees.minDegree == 2);
    CHECK(st.businessDegrees.maxDegree == 3);
    CHECK(std::fabs(st.businessDegrees.avgDegree - 2.5) < 1e-9);

    // --- edge case: empty input must not crash ---
    BipartiteGraph empty = buildGraph({});
    GraphStats es = computeStats(empty);
    CHECK(empty.edgeCount == 0);
    CHECK(es.reviewerCount == 0);
    CHECK(es.businessCount == 0);
    CHECK(es.reviewerDegrees.distribution.empty());

    // --- edge case: reviewer and business spaces are separate ---
    BipartiteGraph same = buildGraph({makeReview("X", "X")});
    CHECK(same.reviewers.find("X") == 0);
    CHECK(same.businesses.find("X") == 0);
    CHECK(same.edgeCount == 1);

    if (failures == 0) {
        std::cout << "All tests passed.\n";
        return 0;
    }
    std::cout << failures << " check(s) failed.\n";
    return 1;
}