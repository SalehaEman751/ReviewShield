// bipartite_graph.cpp
// ID mapping and bipartite graph construction. See BipartiteGraph.h.

#include "BipartiteGraph.h"

// ---------- IdMap ----------

int IdMap::getOrAdd(const std::string &name) {
    auto it = toId_.find(name);
    if (it != toId_.end()) return it->second;  // already known
    const int id = static_cast<int>(names_.size());
    toId_.emplace(name, id);
    names_.push_back(name);
    return id;
}

int IdMap::find(const std::string &name) const {
    auto it = toId_.find(name);
    return it == toId_.end() ? -1 : it->second;
}

const std::string &IdMap::name(int id) const {
    return names_[static_cast<size_t>(id)];
}

int IdMap::size() const {
    return static_cast<int>(names_.size());
}

// ---------- graph construction ----------

BipartiteGraph buildGraph(const std::vector<Review> &reviews) {
    BipartiteGraph g;
    for (const Review &r : reviews) {
        const int u = g.reviewers.getOrAdd(r.userId);
        const int b = g.businesses.getOrAdd(r.businessId);

        // Grow the adjacency lists when a brand-new node appears.
        if (static_cast<size_t>(u) >= g.reviewerBusinesses.size())
            g.reviewerBusinesses.resize(static_cast<size_t>(u) + 1);
        if (static_cast<size_t>(b) >= g.businessReviewers.size())
            g.businessReviewers.resize(static_cast<size_t>(b) + 1);

        // The set tells us whether this (reviewer, business) pair is new.
        const bool isNew = g.reviewerBusinesses[static_cast<size_t>(u)].insert(b).second;
        if (isNew) {
            g.businessReviewers[static_cast<size_t>(b)].push_back(u);
            ++g.edgeCount;
        } else {
            ++g.duplicatePairsIgnored;
        }
    }
    return g;
}

// ---------- statistics ----------

namespace {

// Builds a summary from a list of node degrees.
DegreeSummary summarise(const std::vector<int> &degrees) {
    DegreeSummary s;
    if (degrees.empty()) return s;
    s.minDegree = degrees[0];
    s.maxDegree = degrees[0];
    long total = 0;
    for (int d : degrees) {
        if (d < s.minDegree) s.minDegree = d;
        if (d > s.maxDegree) s.maxDegree = d;
        total += d;
        ++s.distribution[d];
    }
    s.avgDegree = static_cast<double>(total) / static_cast<double>(degrees.size());
    return s;
}

}  // namespace

GraphStats computeStats(const BipartiteGraph &graph) {
    GraphStats st;
    st.reviewerCount = graph.reviewers.size();
    st.businessCount = graph.businesses.size();
    st.edgeCount = graph.edgeCount;

    std::vector<int> reviewerDeg;
    reviewerDeg.reserve(graph.reviewerBusinesses.size());
    for (const auto &s : graph.reviewerBusinesses)
        reviewerDeg.push_back(static_cast<int>(s.size()));

    std::vector<int> businessDeg;
    businessDeg.reserve(graph.businessReviewers.size());
    for (const auto &v : graph.businessReviewers)
        businessDeg.push_back(static_cast<int>(v.size()));

    st.reviewerDegrees = summarise(reviewerDeg);
    st.businessDegrees = summarise(businessDeg);
    return st;
}