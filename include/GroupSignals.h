// GroupSignals.h
// Timing and rating-similarity signals for candidate groups.
// Works only on loaded reviews and a BipartiteGraph; it never reads files, so
// it can never read ground_truth.csv. Signals describe a suspicious pattern,
// NOT proof of fraud.

#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

#include "BipartiteGraph.h"
#include "CandidateGroup.h"
#include "Review.h"
#include "SuspiciousGroup.h"

// Default timing window: 24 hours. The synthetic generator plants each ring's
// reviews for a business within 6 hours (its --window-hours default), so a
// 24-hour window catches them with margin. Callers can pass any window.
constexpr int64_t kDefaultWindowSeconds = 24 * 3600;

// Finds the review a reviewer wrote for a business, by integer IDs.
// The index keeps a reference to `reviews`, so that vector must outlive it.
// If the same (reviewer, business) pair appears more than once, the latest
// review is kept (same rule as the dataset cleaning) and the extra is counted.
class ReviewIndex {
public:
    ReviewIndex(const BipartiteGraph &graph, const std::vector<Review> &reviews);
    const Review *find(int reviewer, int business) const;  // nullptr if none
    long duplicatesIgnored() const { return duplicates_; }

private:
    const std::vector<Review> &reviews_;
    std::unordered_map<uint64_t, size_t> index_;  // (reviewer << 32 | business) -> position
    long duplicates_ = 0;
};

// Sliding window: the largest number of timestamps that fit in one window
// (last - first <= windowSeconds). Sorts a copy, then two pointers.
// Time O(n log n). Optionally returns the first and last timestamp of that window.
int maxInWindow(std::vector<int64_t> times, int64_t windowSeconds,
                int64_t *bestStart = nullptr, int64_t *bestEnd = nullptr);

// Population standard deviation (0 for fewer than 2 values).
double populationStdDev(const std::vector<double> &values);

// Signals for one group. totalScore and reason are left for the scoring step.
// Time O(sum over shared businesses of m log m), m = members who reviewed it.
SuspiciousGroup computeSignals(const CandidateGroup &group, const ReviewIndex &index,
                               int64_t windowSeconds = kDefaultWindowSeconds);

// Signals for every group, in the same order.
std::vector<SuspiciousGroup> computeAllSignals(const std::vector<CandidateGroup> &groups,
                                               const ReviewIndex &index,
                                               int64_t windowSeconds = kDefaultWindowSeconds);
