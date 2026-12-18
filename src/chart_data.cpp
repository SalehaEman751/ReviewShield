// chart_data.cpp
// See ChartData.h. No GUI code.

#include "ChartData.h"

#include <algorithm>
#include <cmath>

std::vector<int> histogram(const std::vector<double> &values, double lo, double hi, int bins) {
    if (bins < 1 || !(hi > lo)) return {};
    std::vector<int> counts(static_cast<size_t>(bins), 0);
    const double width = (hi - lo) / bins;
    for (double v : values) {
        if (std::isnan(v)) continue;
        int b = static_cast<int>(std::floor((v - lo) / width));
        b = std::max(0, std::min(bins - 1, b));  // clamp; v == hi lands in the last bin
        ++counts[static_cast<size_t>(b)];
    }
    return counts;
}

std::vector<double> groupScores(const std::vector<SuspiciousGroup> &groups) {
    std::vector<double> scores;
    scores.reserve(groups.size());
    for (const SuspiciousGroup &g : groups) scores.push_back(g.totalScore);
    return scores;
}

std::vector<int> groupSizeCounts(const std::vector<SuspiciousGroup> &groups, int maxSize) {
    if (maxSize < 2) return {};
    std::vector<int> counts(static_cast<size_t>(maxSize - 1), 0);
    for (const SuspiciousGroup &g : groups) {
        const int size = static_cast<int>(g.candidate.reviewers.size());
        if (size < 2) continue;  // a candidate group always has at least 2 reviewers
        ++counts[static_cast<size_t>(std::min(size, maxSize) - 2)];
    }
    return counts;
}

double topKCutoff(const std::vector<SuspiciousGroup> &groups, const std::vector<size_t> &ranked) {
    if (ranked.empty()) return -1.0;
    return groups[ranked.back()].totalScore;
}

bool timeExtent(const std::vector<int64_t> &times, int64_t &first, int64_t &last) {
    if (times.empty()) return false;
    const auto mm = std::minmax_element(times.begin(), times.end());
    first = *mm.first;
    last = *mm.second;
    return true;
}

std::vector<int> scoreBandCounts(const std::vector<SuspiciousGroup> &groups, const std::vector<double> &cuts) {
    std::vector<int> counts(cuts.size() + 1, 0);
    for (const SuspiciousGroup &g : groups) {
        size_t band = 0;
        while (band < cuts.size() && g.totalScore >= cuts[band]) ++band;
        ++counts[band];
    }
    return counts;
}

int burstGroupCount(const std::vector<SuspiciousGroup> &groups) {
    int n = 0;
    for (const SuspiciousGroup &g : groups)
        if (g.burstBusinesses > 0) ++n;
    return n;
}

std::vector<int> starCounts(const std::vector<double> &stars) {
    std::vector<int> counts(5, 0);
    for (double s : stars) {
        if (std::isnan(s)) continue;
        const int k = std::max(1, std::min(5, static_cast<int>(std::lround(s))));
        ++counts[static_cast<size_t>(k - 1)];
    }
    return counts;
}
