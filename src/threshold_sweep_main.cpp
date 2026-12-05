// threshold_sweep_main.cpp
// Temporary exploratory program: for several Jaccard cutoffs, builds the
// reviewer-reviewer edges (shared >= 2) and candidate groups (DSU, checked
// against BFS) and prints edge counts, group counts and group-size distributions.
// Usage: threshold_sweep <csv path>   (default: the REAL dataset)
// Run real and synthetic files separately; they are never merged.
// Never reads ground_truth.csv. Groups are suspicious patterns, not proof of fraud.
// Existing library code is NOT changed by this program.

#include <iostream>
#include <map>
#include <string>
#include <vector>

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

    std::cout << "File: " << path << "\n";
    std::cout << "Rows read: " << lr.rowsRead << ", skipped: " << lr.rowsSkipped << "\n";
    std::cout << "Reviewers: " << g.reviewers.size() << ", businesses: " << g.businesses.size() << "\n";

    const std::vector<double> thresholds = {0.0, 0.5, 0.7, 0.9};
    bool allAgree = true;

    for (double t : thresholds) {
        std::vector<ReviewerEdge> edges = findEdges(g, 2, t);
        std::vector<CandidateGroup> dsu = findCandidateGroups(g, edges);
        std::vector<CandidateGroup> bfs = findCandidateGroupsBfs(g, edges);

        bool agree = dsu.size() == bfs.size();
        for (size_t i = 0; agree && i < dsu.size(); ++i)
            if (dsu[i].reviewers != bfs[i].reviewers) agree = false;
        if (!agree) allAgree = false;

        long members = 0;
        std::map<int, int> sizeDist;
        for (const CandidateGroup &c : dsu) {
            members += static_cast<long>(c.reviewers.size());
            ++sizeDist[static_cast<int>(c.reviewers.size())];
        }

        std::cout << "\n--- minJaccard = " << t << " ---\n";
        std::cout << "Edges: " << edges.size() << "\n";
        std::cout << "Candidate groups: " << dsu.size() << " (DSU/BFS agree: "
                  << (agree ? "YES" : "NO") << ")\n";
        std::cout << "Reviewers in groups: " << members << "\n";
        std::cout << "Largest group: " << (dsu.empty() ? 0 : dsu[0].reviewers.size()) << " reviewers\n";
        std::cout << "Group size distribution (size: number of groups):\n";
        for (const auto &kv : sizeDist) std::cout << "  " << kv.first << ": " << kv.second << "\n";
    }
    return allAgree ? 0 : 2;
}