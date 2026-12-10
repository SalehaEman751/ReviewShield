// scoring.cpp
// Suspicion score, reason text and top-k ranking. See Scoring.h.

#include "Scoring.h"

#include <algorithm>
#include <cstdio>
#include <queue>

double sharedComponent(size_t sharedBusinesses) {
    if (sharedBusinesses <= 2) return 0.0;
    return std::min(1.0, static_cast<double>(sharedBusinesses - 2) / 4.0);
}

double sizeComponent(size_t reviewers) {
    if (reviewers <= 2) return 0.0;
    return std::min(1.0, static_cast<double>(reviewers - 2) / 6.0);
}

double computeScore(const SuspiciousGroup &g, const ScoreWeights &w) {
    const double sum = w.timing * g.timingScore + w.rating * g.ratingScore +
                       w.jaccard * g.candidate.avgJaccard +
                       w.shared * sharedComponent(g.candidate.sharedBusinesses.size()) +
                       w.size * sizeComponent(g.candidate.reviewers.size());
    return 100.0 * sum;
}

std::string buildReason(const SuspiciousGroup &g) {
    char buf[256];
    std::string out;
    const size_t shared = g.candidate.sharedBusinesses.size();
    std::snprintf(buf, sizeof buf, "%zu reviewers share %zu businesses (avg Jaccard %.2f).",
                  g.candidate.reviewers.size(), shared, g.candidate.avgJaccard);
    out += buf;

    const double hours = static_cast<double>(g.windowSeconds) / 3600.0;
    if (g.burstBusinesses > 0)
        std::snprintf(buf, sizeof buf, " Members posted within %.0f h of each other on %d of %zu shared businesses.",
                      hours, g.burstBusinesses, shared);
    else
        std::snprintf(buf, sizeof buf, " No two members posted within %.0f h on any shared business.", hours);
    out += buf;

    if (g.ratingScore >= 0.999)
        out += " Members gave identical ratings on every shared business.";
    else if (g.ratingScore >= 0.75)
        out += " Members gave similar ratings.";
    else
        out += " Members' ratings differ noticeably.";

    out += " Suspicious pattern, not proof of fraud.";
    return out;
}

void scoreAll(std::vector<SuspiciousGroup> &groups, const ScoreWeights &w) {
    for (SuspiciousGroup &g : groups) {
        g.totalScore = computeScore(g, w);
        g.reason = buildReason(g);
    }
}

namespace {

// true if group i ranks above group j
struct RanksAbove {
    const std::vector<SuspiciousGroup> *groups;
    bool operator()(size_t i, size_t j) const {
        const double si = (*groups)[i].totalScore, sj = (*groups)[j].totalScore;
        return si != sj ? si > sj : i < j;
    }
};

}  // namespace

std::vector<size_t> topKByHeap(const std::vector<SuspiciousGroup> &groups, size_t k) {
    std::vector<size_t> out;
    if (k == 0) return out;
    // With comparator "ranks above", std::priority_queue keeps the group that
    // ranks LOWEST on top: a min-heap by rank.
    RanksAbove above{&groups};
    std::priority_queue<size_t, std::vector<size_t>, RanksAbove> heap(above);
    for (size_t i = 0; i < groups.size(); ++i) {
        if (heap.size() < k) {
            heap.push(i);
        } else if (above(i, heap.top())) {
            heap.pop();  // drop the weakest kept group
            heap.push(i);
        }
    }
    while (!heap.empty()) {
        out.push_back(heap.top());
        heap.pop();
    }
    std::reverse(out.begin(), out.end());  // best first
    return out;
}

std::vector<size_t> rankAllBySort(const std::vector<SuspiciousGroup> &groups) {
    std::vector<size_t> order(groups.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::sort(order.begin(), order.end(), RanksAbove{&groups});
    return order;
}
