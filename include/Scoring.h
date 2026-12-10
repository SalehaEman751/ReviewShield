// Scoring.h
// Suspicion score, reason text and top-k ranking for SuspiciousGroups.
// A high score is a suspicious pattern, NOT proof of fraud.

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "SuspiciousGroup.h"

// Weights of the five components (each component is in [0, 1]).
// They should add up to 1 so that totalScore is in [0, 100].
// Initial values; the context document leaves exact weights to tuning.
struct ScoreWeights {
    double timing = 0.35;   // timingScore (sliding window)
    double rating = 0.20;   // ratingScore (similar stars)
    double jaccard = 0.15;  // candidate.avgJaccard
    double shared = 0.15;   // number of shared businesses, see sharedComponent
    double size = 0.15;     // number of reviewers, see sizeComponent
};

// 2 shared businesses (the edge minimum) -> 0, 6 or more -> 1, linear between.
double sharedComponent(size_t sharedBusinesses);
// A pair -> 0, 8 or more reviewers -> 1, linear between (pairs occur by chance).
double sizeComponent(size_t reviewers);

// totalScore = 100 * weighted sum of the five components.
double computeScore(const SuspiciousGroup &g, const ScoreWeights &w = ScoreWeights());

// Plain-language reason built from the signals. Always ends with the
// "suspicious pattern, not proof of fraud" wording.
std::string buildReason(const SuspiciousGroup &g);

// Fills totalScore and reason for every group.
void scoreAll(std::vector<SuspiciousGroup> &groups, const ScoreWeights &w = ScoreWeights());

// Ranking order: higher totalScore first; ties by lower index (earlier group_id).
// Both return indices into `groups`.

// Min-heap of size k: the heap top is the weakest group kept so far.
// Time O(G log k), extra space O(k).
std::vector<size_t> topKByHeap(const std::vector<SuspiciousGroup> &groups, size_t k);

// Full sort, used to check the heap. Time O(G log G).
std::vector<size_t> rankAllBySort(const std::vector<SuspiciousGroup> &groups);
