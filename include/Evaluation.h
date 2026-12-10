// Evaluation.h
// Compares flagged groups with the planted synthetic rings in ground_truth.csv.
// This is the ONLY part of ReviewShield that reads ground_truth.csv; the
// detection pipeline (loader, graph, edges, groups, signals, scoring) never does.
// Results on synthetic rings measure how well planted patterns are recovered.
// They say nothing about fraud in the real data: a flagged real group is a
// suspicious pattern, NOT proof of fraud.

#pragma once

#include <set>
#include <string>
#include <vector>

#include "SuspiciousGroup.h"

// One planted ring from ground_truth.csv (columns ring_id,user_id,business_id).
struct PlantedRing {
    std::string ringId;
    std::set<std::string> reviewers;
    std::set<std::string> businesses;
};

struct GroundTruthLoad {
    bool opened = false;
    std::vector<PlantedRing> rings;  // sorted by ringId
    long rowsRead = 0;               // non-blank data rows (header excluded)
    long rowsSkipped = 0;            // rows without exactly 3 non-empty fields
};

GroundTruthLoad loadGroundTruth(const std::string &path);

// |A ∩ B| / |A ∪ B| for two sets of string IDs; 0 if both are empty.
double setJaccard(const std::set<std::string> &a, const std::set<std::string> &b);

// A flagged group "matches" a ring when the Jaccard similarity of their
// reviewer sets is at least this value (the usual majority-overlap rule).
constexpr double kDefaultMatchOverlap = 0.5;

// Default flag threshold on totalScore (0-100). Chosen before looking at
// evaluation results as the midpoint of the score range; see the design note.
constexpr double kDefaultFlagScore = 60.0;

struct EvalResult {
    // group level
    int flagged = 0;          // groups with totalScore >= threshold
    int flaggedMatching = 0;  // flagged groups that match some ring
    int rings = 0;            // planted rings
    int ringsDetected = 0;    // rings matched by at least one flagged group
    double precision = 0.0;   // flaggedMatching / flagged (0 if nothing flagged)
    double recall = 0.0;      // ringsDetected / rings (0 if no rings)
    double f1 = 0.0;
    // reviewer level
    long memberTruePos = 0;   // flagged reviewers who belong to a ring
    long memberFalsePos = 0;  // flagged reviewers who belong to no ring
    long memberFalseNeg = 0;  // ring reviewers in no flagged group
    double memberPrecision = 0.0;
    double memberRecall = 0.0;
};

// flaggedMembers: the reviewer IDs (original strings) of each flagged group.
EvalResult evaluateGroups(const std::vector<std::set<std::string>> &flaggedMembers,
                          const std::vector<PlantedRing> &rings,
                          double minOverlap = kDefaultMatchOverlap);

// Indices of groups with totalScore >= threshold, in input order.
std::vector<size_t> flagByScore(const std::vector<SuspiciousGroup> &groups, double threshold);
