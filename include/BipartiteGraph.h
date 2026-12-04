// BipartiteGraph.h
// Maps string IDs to integers and builds the bipartite reviewer-business graph.
// Works only on a vector<Review>; it never reads files (so it can never read
// ground_truth.csv). A group found later is a suspicious pattern, NOT proof of fraud.

#pragma once

#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "Review.h"

// Turns string IDs ("U1", "SYN_R03_U05") into small integers 0, 1, 2, ...
// in first-seen order, and back again.
class IdMap {
public:
    int getOrAdd(const std::string &name);    // existing ID, or assigns the next new one
    int find(const std::string &name) const;  // ID, or -1 if the name is unknown
    const std::string &name(int id) const;    // original string for an ID (id must be valid)
    int size() const;                         // how many distinct names so far

private:
    std::unordered_map<std::string, int> toId_;  // string -> integer
    std::vector<std::string> names_;             // integer -> string
};

// The bipartite graph. Reviewers and businesses have SEPARATE ID spaces:
// reviewer 0 and business 0 are different entities.
struct BipartiteGraph {
    IdMap reviewers;
    IdMap businesses;
    std::vector<std::set<int>> reviewerBusinesses;   // index = reviewer ID -> its businesses
    std::vector<std::vector<int>> businessReviewers; // index = business ID -> its reviewers
    long edgeCount = 0;                // distinct (reviewer, business) pairs
    long duplicatePairsIgnored = 0;    // repeat pairs that were not counted twice
};

// Summary of node degrees on one side of the graph.
struct DegreeSummary {
    int minDegree = 0;
    int maxDegree = 0;
    double avgDegree = 0.0;
    std::map<int, int> distribution;  // degree -> number of nodes with that degree
};

struct GraphStats {
    int reviewerCount = 0;
    int businessCount = 0;
    long edgeCount = 0;
    DegreeSummary reviewerDegrees;  // businesses reviewed per reviewer
    DegreeSummary businessDegrees;  // reviewers per business
};

// Builds the graph from loaded reviews. Time O(N log d) for N reviews and
// reviewer degree d; space O(N). Never compares pairs of reviewers.
BipartiteGraph buildGraph(const std::vector<Review> &reviews);

// Counts and degree distributions for a built graph. Time O(V).
GraphStats computeStats(const BipartiteGraph &graph);