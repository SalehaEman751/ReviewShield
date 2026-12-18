// ChartData.h
// Numbers behind the GUI charts, computed without any GUI code so they can be
// tested: score histogram, group-size counts, score bands, burst counts, star
// counts, the score of the last group kept in the top k, and the time span of a
// group's reviews.
// A ranked group is a suspicious pattern, NOT proof of fraud.

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "SuspiciousGroup.h"

// Counts values into `bins` equal-width bins over [lo, hi]. A value equal to
// hi goes into the last bin; values outside [lo, hi] are clamped into the
// first or last bin. Returns an empty vector if bins < 1 or hi <= lo.
std::vector<int> histogram(const std::vector<double> &values, double lo, double hi, int bins);

// Every group's totalScore, in group order.
std::vector<double> groupScores(const std::vector<SuspiciousGroup> &groups);

// counts[i] = number of groups with (2 + i) reviewers, for i = 0 .. maxSize-2.
// Groups with maxSize or more reviewers are counted in the last entry
// ("maxSize+"). Returns an empty vector if maxSize < 2.
std::vector<int> groupSizeCounts(const std::vector<SuspiciousGroup> &groups, int maxSize);

// Score of the last (lowest) group in `ranked`, or -1 if ranked is empty.
double topKCutoff(const std::vector<SuspiciousGroup> &groups, const std::vector<size_t> &ranked);

// Groups per score band: counts[0] = score < cuts[0], counts[i] = cuts[i-1] <=
// score < cuts[i], last = score >= cuts.back(). cuts must be increasing.
std::vector<int> scoreBandCounts(const std::vector<SuspiciousGroup> &groups, const std::vector<double> &cuts);

// Number of groups with at least one shared business where >= 2 members
// posted inside one window (burstBusinesses > 0).
int burstGroupCount(const std::vector<SuspiciousGroup> &groups);

// counts[s - 1] = number of ratings that round to s stars, s = 1..5. Ratings
// outside 1..5 are clamped.
std::vector<int> starCounts(const std::vector<double> &stars);

// Earliest and latest timestamp in `times`. Returns false if times is empty.
bool timeExtent(const std::vector<int64_t> &times, int64_t &first, int64_t &last);
