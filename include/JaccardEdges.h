// JaccardEdges.h
// Finds reviewer-reviewer edges: two reviewers are connected when they share
// at least `minShared` businesses (approved rule: 2) and their Jaccard
// similarity is at least `minJaccard`.
// Works only on a BipartiteGraph; it never reads files, so it can never read
// ground_truth.csv. An edge is a suspicious pattern, NOT proof of fraud.

#pragma once

#include <vector>

#include "BipartiteGraph.h"

// One edge between two reviewers (integer IDs from graph.reviewers, a < b).
struct ReviewerEdge {
    int a = 0;
    int b = 0;
    int shared = 0;        // number of businesses both reviewed
    double jaccard = 0.0;  // shared / (degree(a) + degree(b) - shared)
};

// Jaccard similarity of two business sets from their sizes and overlap.
// Returns 0.0 if both sets are empty.
double jaccardFromCounts(int sizeA, int sizeB, int shared);

// Default Jaccard cutoff, chosen from the threshold sweep on the real data
// (src/threshold_sweep_main.cpp). Callers can still pass 0.0, 0.9 or any value.
constexpr double kDefaultMinJaccard = 0.7;

// Builds the edges without comparing all reviewer pairs: for each business it
// counts shared businesses only for reviewers listed under that business.
// Time: sum over businesses of (reviewers per business)^2; space: O(pairs seen).
// Result is sorted by (a, b) so output is deterministic.
std::vector<ReviewerEdge> findEdges(const BipartiteGraph &graph,
                                    int minShared = 2,
                                    double minJaccard = kDefaultMinJaccard);