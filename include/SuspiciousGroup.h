// SuspiciousGroup.h
// A candidate group plus the signals computed for it in the second half:
// timing (per-business sliding window) and rating similarity, and later a
// total suspicion score and a reason text.
// A SuspiciousGroup is a suspicious pattern, NOT proof of fraud.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "CandidateGroup.h"

// Signals for ONE shared business of a group, using only the reviews that
// group members wrote for that business.
struct BusinessSignal {
    int business = -1;          // business ID (graph.businesses)
    int reviewCount = 0;        // group members who reviewed this business (>= 2)

    // Timing (sliding window over the sorted timestamps)
    int maxInWindow = 0;        // most member reviews inside one window
    int64_t windowStart = 0;    // first timestamp of that densest window
    int64_t windowEnd = 0;      // last timestamp of that densest window
    double burstFraction = 0.0; // maxInWindow / reviewCount, or 0 if maxInWindow < 2

    // Ratings
    double meanStars = 0.0;
    double starsStdDev = 0.0;   // population standard deviation
    double starsRange = 0.0;    // max - min
    double ratingSimilarity = 0.0;  // 1 - starsStdDev / 2, in [0, 1]
};

struct SuspiciousGroup {
    CandidateGroup candidate;              // reviewers, sharedBusinesses, avgJaccard
    std::vector<BusinessSignal> businesses;  // one per candidate.sharedBusinesses, same order
    int64_t windowSeconds = 0;             // window used for the timing signal
    int burstBusinesses = 0;               // businesses with maxInWindow >= 2

    double timingScore = 0.0;  // mean burstFraction over shared businesses, [0, 1]
    double ratingScore = 0.0;  // mean ratingSimilarity over shared businesses, [0, 1]

    // Filled by the scoring step (Scoring.h), not by computeSignals.
    double totalScore = 0.0;   // [0, 100]
    std::string reason;        // plain-language explanation
};
