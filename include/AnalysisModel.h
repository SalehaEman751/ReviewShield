// AnalysisModel.h
// Everything the GUI shows, computed without any GUI code so it can be tested:
// it runs the detection pipeline on one review CSV (load -> graph -> edges ->
// groups -> signals -> score -> top-k) and answers detail questions about one
// group. It never reads ground_truth.csv.
// A ranked group is a suspicious pattern, NOT proof of fraud.

#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "BipartiteGraph.h"
#include "GroupSignals.h"
#include "JaccardEdges.h"
#include "Review.h"
#include "Scoring.h"
#include "SuspiciousGroup.h"

// What kind of data is loaded. Real and synthetic are always separate runs and
// always labelled.
enum class DataKind { Real, Synthetic, Other };

struct RunParams {
    double windowHours = 24.0;
    double minJaccard = 0.7;  // kDefaultMinJaccard
    int topK = 50;            // how many ranked groups to keep (min-heap)
};

// One member's review of one shared business (for the detail view).
struct MemberReview {
    std::string reviewer;
    double stars = 0.0;
    std::string date;       // original text
    int64_t timestamp = 0;
};

// How many of the 0-100 points each component contributed.
struct ScoreParts {
    double timing = 0.0, rating = 0.0, jaccard = 0.0, shared = 0.0, size = 0.0;
    double total() const { return timing + rating + jaccard + shared + size; }
};

ScoreParts scoreParts(const SuspiciousGroup &g, const ScoreWeights &w = ScoreWeights());

// Short label and longer banner for a data kind.
const char *dataKindLabel(DataKind kind);
const char *dataKindBanner(DataKind kind);

class AnalysisModel {
public:
    // Runs the whole pipeline. On failure returns false, error() says why, and
    // the previous results are cleared.
    bool run(const std::string &path, DataKind kind, const RunParams &params);

    bool loaded() const { return loaded_; }
    const std::string &error() const { return error_; }
    const std::string &path() const { return path_; }
    DataKind kind() const { return kind_; }
    const RunParams &params() const { return params_; }
    long rowsRead() const { return rowsRead_; }
    long rowsSkipped() const { return rowsSkipped_; }
    int reviewerCount() const { return graph_.reviewers.size(); }
    int businessCount() const { return graph_.businesses.size(); }
    size_t edgeCount() const { return edgeCount_; }

    // All scored groups, in group_id order (group_id = index + 1, same as
    // export_groups and rank_groups for the same file and minJaccard).
    const std::vector<SuspiciousGroup> &groups() const { return groups_; }
    // Indices into groups(), best first, at most params().topK of them.
    const std::vector<size_t> &ranked() const { return ranked_; }

    std::string reviewerName(int id) const { return graph_.reviewers.name(id); }
    std::string businessName(int id) const { return graph_.businesses.name(id); }

    // The group members' reviews of one business, oldest first.
    std::vector<MemberReview> memberReviews(size_t groupIndex, int business) const;

    // Every pair of the group's members that reviewed at least one business in
    // common (for the GUI's network view), with the shared count and Jaccard
    // over all their reviews. a and b are reviewer IDs, a before b in the
    // group's reviewer order. A pair is a similarity edge when shared >= 2 and
    // jaccard >= params().minJaccard.
    std::vector<ReviewerEdge> memberPairs(size_t groupIndex) const;

private:
    bool loaded_ = false;
    std::string error_, path_;
    DataKind kind_ = DataKind::Other;
    RunParams params_;
    long rowsRead_ = 0, rowsSkipped_ = 0;
    size_t edgeCount_ = 0;
    std::vector<Review> reviews_;
    BipartiteGraph graph_;
    std::unique_ptr<ReviewIndex> index_;  // refers to reviews_, rebuilt on every run
    std::vector<SuspiciousGroup> groups_;
    std::vector<size_t> ranked_;
};
