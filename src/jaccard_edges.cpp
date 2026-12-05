// jaccard_edges.cpp
// Reviewer-reviewer edges via shared-business counting. See JaccardEdges.h.

#include "JaccardEdges.h"

#include <algorithm>
#include <cstdint>
#include <unordered_map>

double jaccardFromCounts(int sizeA, int sizeB, int shared) {
    const int unionSize = sizeA + sizeB - shared;
    if (unionSize <= 0) return 0.0;
    return static_cast<double>(shared) / static_cast<double>(unionSize);
}

std::vector<ReviewerEdge> findEdges(const BipartiteGraph &graph, int minShared, double minJaccard) {
    if (minShared < 1) minShared = 1;

    // Key = (smaller reviewer ID << 32) | larger reviewer ID.
    // Value = number of businesses the pair has in common.
    std::unordered_map<std::uint64_t, int> counts;

    for (const std::vector<int> &list : graph.businessReviewers) {
        for (size_t i = 0; i < list.size(); ++i) {
            const int u = list[i];
            // A reviewer with fewer than minShared businesses can never qualify.
            if (static_cast<int>(graph.reviewerBusinesses[static_cast<size_t>(u)].size()) < minShared) continue;
            for (size_t j = i + 1; j < list.size(); ++j) {
                const int v = list[j];
                if (static_cast<int>(graph.reviewerBusinesses[static_cast<size_t>(v)].size()) < minShared) continue;
                const std::uint64_t lo = static_cast<std::uint64_t>(std::min(u, v));
                const std::uint64_t hi = static_cast<std::uint64_t>(std::max(u, v));
                ++counts[(lo << 32) | hi];
            }
        }
    }

    std::vector<ReviewerEdge> edges;
    for (const auto &kv : counts) {
        if (kv.second < minShared) continue;
        ReviewerEdge e;
        e.a = static_cast<int>(kv.first >> 32);
        e.b = static_cast<int>(kv.first & 0xFFFFFFFFu);
        e.shared = kv.second;
        e.jaccard = jaccardFromCounts(
            static_cast<int>(graph.reviewerBusinesses[static_cast<size_t>(e.a)].size()),
            static_cast<int>(graph.reviewerBusinesses[static_cast<size_t>(e.b)].size()),
            e.shared);
        if (e.jaccard >= minJaccard) edges.push_back(e);
    }

    std::sort(edges.begin(), edges.end(), [](const ReviewerEdge &x, const ReviewerEdge &y) {
        return x.a != y.a ? x.a < y.a : x.b < y.b;
    });
    return edges;
}