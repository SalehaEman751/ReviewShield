// analysis_model.cpp
// GUI-independent model behind the ReviewShield GUI. See AnalysisModel.h.

#include "AnalysisModel.h"

#include <algorithm>

#include "CandidateGroups.h"
#include "CsvLoader.h"

ScoreParts scoreParts(const SuspiciousGroup &g, const ScoreWeights &w) {
    ScoreParts p;
    p.timing = 100.0 * w.timing * g.timingScore;
    p.rating = 100.0 * w.rating * g.ratingScore;
    p.jaccard = 100.0 * w.jaccard * g.candidate.avgJaccard;
    p.shared = 100.0 * w.shared * sharedComponent(g.candidate.sharedBusinesses.size());
    p.size = 100.0 * w.size * sizeComponent(g.candidate.reviewers.size());
    return p;
}

const char *dataKindLabel(DataKind kind) {
    switch (kind) {
        case DataKind::Real: return "REAL";
        case DataKind::Synthetic: return "SYNTHETIC";
        default: return "OTHER FILE";
    }
}

const char *dataKindBanner(DataKind kind) {
    switch (kind) {
        case DataKind::Real:
            return "REAL DATA (Yelp subset). Exploratory only: there are no fraud labels.";
        case DataKind::Synthetic:
            return "SYNTHETIC DATA. Planted rings made by tools/ring_generator, not real reviewers.";
        default:
            return "OTHER FILE. Results are labelled neither real nor synthetic.";
    }
}

bool AnalysisModel::run(const std::string &path, DataKind kind, const RunParams &params) {
    // Clear everything first, so a failed run never shows stale results.
    loaded_ = false;
    error_.clear();
    path_ = path;
    kind_ = kind;
    params_ = params;
    rowsRead_ = rowsSkipped_ = 0;
    edgeCount_ = 0;
    index_.reset();
    groups_.clear();
    ranked_.clear();
    reviews_.clear();
    graph_ = BipartiteGraph();

    // Written as !(ok) so that NaN values are rejected too. The window is capped
    // at 100 years so that converting it to seconds cannot overflow.
    if (!(params.windowHours >= 0.0 && params.windowHours <= 876000.0) ||
        !(params.minJaccard >= 0.0 && params.minJaccard <= 1.0) || params.topK < 1) {
        error_ = "Invalid settings (window 0 to 876000 hours, minJaccard 0 to 1, top k >= 1).";
        return false;
    }
    LoadResult lr = loadReviews(path);
    if (!lr.opened) {
        error_ = "Cannot open " + path + " (run the program from the project root).";
        return false;
    }
    rowsRead_ = lr.rowsRead;
    rowsSkipped_ = lr.rowsSkipped;
    reviews_ = std::move(lr.reviews);

    graph_ = buildGraph(reviews_);
    std::vector<ReviewerEdge> edges = findEdges(graph_, 2, params.minJaccard);
    edgeCount_ = edges.size();
    std::vector<CandidateGroup> cands = findCandidateGroups(graph_, edges);
    index_.reset(new ReviewIndex(graph_, reviews_));
    groups_ = computeAllSignals(cands, *index_, static_cast<int64_t>(params.windowHours * 3600.0));
    scoreAll(groups_);
    ranked_ = topKByHeap(groups_, static_cast<size_t>(params.topK));
    loaded_ = true;
    return true;
}

std::vector<ReviewerEdge> AnalysisModel::memberPairs(size_t groupIndex) const {
    std::vector<ReviewerEdge> out;
    if (!loaded_ || groupIndex >= groups_.size()) return out;
    const std::vector<int> &members = groups_[groupIndex].candidate.reviewers;
    for (size_t i = 0; i < members.size(); ++i)
        for (size_t j = i + 1; j < members.size(); ++j) {
            const std::set<int> &a = graph_.reviewerBusinesses[static_cast<size_t>(members[i])];
            const std::set<int> &b = graph_.reviewerBusinesses[static_cast<size_t>(members[j])];
            int shared = 0;
            for (int x : a)
                if (b.count(x)) ++shared;
            if (shared == 0) continue;
            ReviewerEdge e;
            e.a = members[i];
            e.b = members[j];
            e.shared = shared;
            e.jaccard = jaccardFromCounts(static_cast<int>(a.size()), static_cast<int>(b.size()), shared);
            out.push_back(e);
        }
    return out;
}

std::vector<MemberReview> AnalysisModel::memberReviews(size_t groupIndex, int business) const {
    std::vector<MemberReview> out;
    if (!loaded_ || groupIndex >= groups_.size()) return out;
    for (int r : groups_[groupIndex].candidate.reviewers) {
        const Review *rv = index_->find(r, business);
        if (!rv) continue;
        MemberReview m;
        m.reviewer = graph_.reviewers.name(r);
        m.stars = rv->stars;
        m.date = rv->date;
        m.timestamp = rv->timestamp;
        out.push_back(m);
    }
    std::sort(out.begin(), out.end(), [](const MemberReview &a, const MemberReview &b) {
        return a.timestamp != b.timestamp ? a.timestamp < b.timestamp : a.reviewer < b.reviewer;
    });
    return out;
}
