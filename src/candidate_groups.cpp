// candidate_groups.cpp
// Candidate groups from reviewer-reviewer edges. See CandidateGroups.h.

#include "CandidateGroups.h"

#include <algorithm>
#include <map>
#include <queue>
#include <unordered_map>

// ---------- DisjointSet ----------

DisjointSet::DisjointSet(int n) : parent_(static_cast<size_t>(n)), size_(static_cast<size_t>(n), 1) {
    for (int i = 0; i < n; ++i) parent_[static_cast<size_t>(i)] = i;
}

int DisjointSet::find(int x) {
    while (parent_[static_cast<size_t>(x)] != x) {
        // path halving: point x at its grandparent while walking up
        parent_[static_cast<size_t>(x)] = parent_[static_cast<size_t>(parent_[static_cast<size_t>(x)])];
        x = parent_[static_cast<size_t>(x)];
    }
    return x;
}

bool DisjointSet::unite(int a, int b) {
    int ra = find(a), rb = find(b);
    if (ra == rb) return false;
    if (size_[static_cast<size_t>(ra)] < size_[static_cast<size_t>(rb)]) std::swap(ra, rb);
    parent_[static_cast<size_t>(rb)] = ra;
    size_[static_cast<size_t>(ra)] += size_[static_cast<size_t>(rb)];
    return true;
}

int DisjointSet::sizeOf(int x) { return size_[static_cast<size_t>(find(x))]; }

// ---------- shared helper: components -> CandidateGroup ----------

namespace {

std::vector<CandidateGroup> assemble(const BipartiteGraph &g,
                                     const std::vector<ReviewerEdge> &edges,
                                     std::vector<std::vector<int>> comps) {
    for (auto &c : comps) std::sort(c.begin(), c.end());
    std::sort(comps.begin(), comps.end(), [](const std::vector<int> &x, const std::vector<int> &y) {
        return x.size() != y.size() ? x.size() > y.size() : x.front() < y.front();
    });

    // Which component does each reviewer belong to?
    std::unordered_map<int, size_t> compOf;
    for (size_t i = 0; i < comps.size(); ++i)
        for (int r : comps[i]) compOf[r] = i;

    // Sum Jaccard over the edges inside each component.
    std::vector<double> sum(comps.size(), 0.0);
    std::vector<long> cnt(comps.size(), 0);
    for (const ReviewerEdge &e : edges) {
        const size_t idx = compOf.at(e.a);
        sum[idx] += e.jaccard;
        ++cnt[idx];
    }

    std::vector<CandidateGroup> groups;
    groups.reserve(comps.size());
    for (size_t i = 0; i < comps.size(); ++i) {
        CandidateGroup grp;
        grp.reviewers = comps[i];
        std::map<int, int> bizCount;  // sorted by business ID
        for (int r : comps[i])
            for (int b : g.reviewerBusinesses[static_cast<size_t>(r)]) ++bizCount[b];
        for (const auto &kv : bizCount)
            if (kv.second >= 2) grp.sharedBusinesses.push_back(kv.first);
        grp.avgJaccard = cnt[i] > 0 ? sum[i] / static_cast<double>(cnt[i]) : 0.0;
        groups.push_back(std::move(grp));
    }
    return groups;
}

}  // namespace

// ---------- DSU version ----------

std::vector<CandidateGroup> findCandidateGroups(const BipartiteGraph &graph,
                                                const std::vector<ReviewerEdge> &edges) {
    const int n = graph.reviewers.size();
    DisjointSet ds(n);
    std::vector<char> involved(static_cast<size_t>(n), 0);
    for (const ReviewerEdge &e : edges) {
        ds.unite(e.a, e.b);
        involved[static_cast<size_t>(e.a)] = 1;
        involved[static_cast<size_t>(e.b)] = 1;
    }
    std::unordered_map<int, std::vector<int>> byRoot;
    for (int r = 0; r < n; ++r)
        if (involved[static_cast<size_t>(r)]) byRoot[ds.find(r)].push_back(r);

    std::vector<std::vector<int>> comps;
    for (auto &kv : byRoot) comps.push_back(std::move(kv.second));
    return assemble(graph, edges, std::move(comps));
}

// ---------- BFS version ----------

std::vector<CandidateGroup> findCandidateGroupsBfs(const BipartiteGraph &graph,
                                                   const std::vector<ReviewerEdge> &edges) {
    const int n = graph.reviewers.size();
    std::vector<std::vector<int>> adj(static_cast<size_t>(n));
    for (const ReviewerEdge &e : edges) {
        adj[static_cast<size_t>(e.a)].push_back(e.b);
        adj[static_cast<size_t>(e.b)].push_back(e.a);
    }
    std::vector<char> seen(static_cast<size_t>(n), 0);
    std::vector<std::vector<int>> comps;
    for (int s = 0; s < n; ++s) {
        if (seen[static_cast<size_t>(s)] || adj[static_cast<size_t>(s)].empty()) continue;
        std::vector<int> comp;
        std::queue<int> q;
        q.push(s);
        seen[static_cast<size_t>(s)] = 1;
        while (!q.empty()) {
            const int u = q.front();
            q.pop();
            comp.push_back(u);
            for (int v : adj[static_cast<size_t>(u)]) {
                if (!seen[static_cast<size_t>(v)]) {
                    seen[static_cast<size_t>(v)] = 1;
                    q.push(v);
                }
            }
        }
        comps.push_back(std::move(comp));
    }
    return assemble(graph, edges, std::move(comps));
}