// candidate_groups_main.cpp
// Temporary exploratory program: loads a review CSV, builds the graph and edges
// (shared >= 2), finds candidate groups with DSU and BFS, checks they agree and
// prints the group-size distribution and the largest groups.
// Usage: candidate_groups <csv path>   (default: the REAL dataset)
// Never reads ground_truth.csv. Groups are suspicious patterns, not proof of fraud.

#include <iostream>
#include <map>
#include <string>

#include "CandidateGroups.h"
#include "CsvLoader.h"

int main(int argc, char **argv) {
    const std::string path = (argc > 1) ? argv[1] : "data/reviewshield_clean.csv";
    LoadResult lr = loadReviews(path);
    if (!lr.opened) {
        std::cerr << "Cannot open " << path << "\n";
        return 1;
    }
    BipartiteGraph g = buildGraph(lr.reviews);
    std::vector<ReviewerEdge> edges = findEdges(g);
    std::vector<CandidateGroup> dsu = findCandidateGroups(g, edges);
    std::vector<CandidateGroup> bfs = findCandidateGroupsBfs(g, edges);

    bool agree = dsu.size() == bfs.size();
    for (size_t i = 0; agree && i < dsu.size(); ++i)
        if (dsu[i].reviewers != bfs[i].reviewers || dsu[i].sharedBusinesses != bfs[i].sharedBusinesses)
            agree = false;

    std::cout << "File: " << path << "\n";
    std::cout << "Rows read: " << lr.rowsRead << ", skipped: " << lr.rowsSkipped << "\n";
    std::cout << "Reviewers: " << g.reviewers.size() << ", businesses: " << g.businesses.size() << "\n";
    std::cout << "Edges: " << edges.size() << "\n";
    std::cout << "Candidate groups (DSU): " << dsu.size() << ", (BFS): " << bfs.size() << "\n";
    std::cout << "DSU and BFS agree: " << (agree ? "YES" : "NO") << "\n";

    std::map<int, int> sizeDist;
    long members = 0;
    for (const CandidateGroup &c : dsu) {
        ++sizeDist[static_cast<int>(c.reviewers.size())];
        members += static_cast<long>(c.reviewers.size());
    }
    std::cout << "Reviewers in groups: " << members << "\n";
    std::cout << "Group size distribution (size: number of groups):\n";
    for (const auto &kv : sizeDist) std::cout << "  " << kv.first << ": " << kv.second << "\n";

    std::cout << "Largest groups (suspicious patterns, not proof of fraud):\n";
    for (size_t i = 0; i < dsu.size() && i < 8; ++i)
        std::cout << "  #" << i + 1 << ": " << dsu[i].reviewers.size() << " reviewers (first: "
                  << g.reviewers.name(dsu[i].reviewers.front()) << "), "
                  << dsu[i].sharedBusinesses.size() << " shared businesses, avg Jaccard "
                  << dsu[i].avgJaccard << "\n";
    return agree ? 0 : 2;
}