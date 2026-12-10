// group_signals.cpp
// Timing (sliding window) and rating-similarity signals. See GroupSignals.h.

#include "GroupSignals.h"

#include <algorithm>
#include <cmath>

namespace {

uint64_t pairKey(int reviewer, int business) {
    return (static_cast<uint64_t>(static_cast<uint32_t>(reviewer)) << 32) |
           static_cast<uint64_t>(static_cast<uint32_t>(business));
}

}  // namespace

// ---------- ReviewIndex ----------

ReviewIndex::ReviewIndex(const BipartiteGraph &graph, const std::vector<Review> &reviews)
    : reviews_(reviews) {
    index_.reserve(reviews.size());
    for (size_t i = 0; i < reviews.size(); ++i) {
        const int r = graph.reviewers.find(reviews[i].userId);
        const int b = graph.businesses.find(reviews[i].businessId);
        if (r < 0 || b < 0) continue;  // not in this graph
        auto ins = index_.emplace(pairKey(r, b), i);
        if (!ins.second) {
            ++duplicates_;
            // keep the latest review for the pair
            if (reviews[i].timestamp > reviews_[ins.first->second].timestamp) ins.first->second = i;
        }
    }
}

const Review *ReviewIndex::find(int reviewer, int business) const {
    auto it = index_.find(pairKey(reviewer, business));
    return it == index_.end() ? nullptr : &reviews_[it->second];
}

// ---------- building blocks ----------

int maxInWindow(std::vector<int64_t> times, int64_t windowSeconds, int64_t *bestStart, int64_t *bestEnd) {
    if (times.empty() || windowSeconds < 0) {
        if (bestStart) *bestStart = 0;
        if (bestEnd) *bestEnd = 0;
        return 0;
    }
    std::sort(times.begin(), times.end());
    int best = 0;
    size_t bestL = 0, bestR = 0, left = 0;
    for (size_t right = 0; right < times.size(); ++right) {
        // shrink from the left until the window fits
        while (times[right] - times[left] > windowSeconds) ++left;
        const int count = static_cast<int>(right - left + 1);
        if (count > best) {
            best = count;
            bestL = left;
            bestR = right;
        }
    }
    if (bestStart) *bestStart = times[bestL];
    if (bestEnd) *bestEnd = times[bestR];
    return best;
}

double populationStdDev(const std::vector<double> &values) {
    if (values.size() < 2) return 0.0;
    double mean = 0.0;
    for (double v : values) mean += v;
    mean /= static_cast<double>(values.size());
    double sq = 0.0;
    for (double v : values) sq += (v - mean) * (v - mean);
    return std::sqrt(sq / static_cast<double>(values.size()));
}

// ---------- signals ----------

SuspiciousGroup computeSignals(const CandidateGroup &group, const ReviewIndex &index, int64_t windowSeconds) {
    SuspiciousGroup sg;
    sg.candidate = group;
    sg.windowSeconds = windowSeconds;

    double timingSum = 0.0, ratingSum = 0.0;
    for (int b : group.sharedBusinesses) {
        std::vector<int64_t> times;
        std::vector<double> stars;
        for (int r : group.reviewers) {
            const Review *rv = index.find(r, b);
            if (!rv) continue;
            times.push_back(rv->timestamp);
            stars.push_back(rv->stars);
        }

        BusinessSignal bs;
        bs.business = b;
        bs.reviewCount = static_cast<int>(times.size());
        if (bs.reviewCount > 0) {
            bs.maxInWindow = maxInWindow(times, windowSeconds, &bs.windowStart, &bs.windowEnd);
            if (bs.maxInWindow >= 2)
                bs.burstFraction = static_cast<double>(bs.maxInWindow) / static_cast<double>(bs.reviewCount);

            double sum = 0.0;
            for (double s : stars) sum += s;
            bs.meanStars = sum / static_cast<double>(stars.size());
            bs.starsStdDev = populationStdDev(stars);
            bs.starsRange = *std::max_element(stars.begin(), stars.end()) -
                            *std::min_element(stars.begin(), stars.end());
            // On a 1-5 scale the population std dev is at most 2.
            bs.ratingSimilarity = std::max(0.0, 1.0 - bs.starsStdDev / 2.0);
        }
        if (bs.maxInWindow >= 2) ++sg.burstBusinesses;
        timingSum += bs.burstFraction;
        ratingSum += bs.ratingSimilarity;
        sg.businesses.push_back(bs);
    }

    if (!sg.businesses.empty()) {
        sg.timingScore = timingSum / static_cast<double>(sg.businesses.size());
        sg.ratingScore = ratingSum / static_cast<double>(sg.businesses.size());
    }
    return sg;
}

std::vector<SuspiciousGroup> computeAllSignals(const std::vector<CandidateGroup> &groups,
                                               const ReviewIndex &index, int64_t windowSeconds) {
    std::vector<SuspiciousGroup> out;
    out.reserve(groups.size());
    for (const CandidateGroup &g : groups) out.push_back(computeSignals(g, index, windowSeconds));
    return out;
}
