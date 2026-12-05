// CandidateGroups.h
// Turns reviewer-reviewer edges into candidate groups (connected components).
// Two independent implementations: DSU and BFS. They must agree.
// Works only on a BipartiteGraph and its edges; it never reads files, so it can
// never read ground_truth.csv. A candidate group is a suspicious pattern to be
// scored later, NOT proof of fraud.

#pragma once

#include <vector>

#include "BipartiteGraph.h"
#include "CandidateGroup.h"
#include "JaccardEdges.h"

// Disjoint set union with path compression and union by size.
class DisjointSet {
public:
    explicit DisjointSet(int n);
    int find(int x);              // representative of x's set
    bool unite(int a, int b);     // merges the sets; false if already together
    int sizeOf(int x);            // size of x's set

private:
    std::vector<int> parent_;
    std::vector<int> size_;
};

// Groups = connected components of the edge graph (only reviewers with at least
// one edge). Fields: reviewers (sorted), sharedBusinesses (businesses reviewed
// by >= 2 members, sorted), avgJaccard (mean over edges inside the group).
// Groups are sorted by size (largest first), then by smallest reviewer ID.

// DSU version. Time about O(E * alpha(V)) plus O(V).
std::vector<CandidateGroup> findCandidateGroups(const BipartiteGraph &graph,
                                                const std::vector<ReviewerEdge> &edges);

// BFS version. Time O(V + E). Same output as the DSU version.
std::vector<CandidateGroup> findCandidateGroupsBfs(const BipartiteGraph &graph,
                                                   const std::vector<ReviewerEdge> &edges);