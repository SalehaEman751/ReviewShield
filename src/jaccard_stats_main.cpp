// jaccard_stats_main.cpp
// Temporary exploratory program: loads a review CSV, builds the graph, finds
// reviewer-reviewer edges (shared >= 2, no Jaccard cutoff) and prints the
// distributions used to choose a Jaccard threshold.
// Usage: jaccard_stats <csv path>   (default: the REAL dataset)
// Never reads ground_truth.csv. Edges are suspicious patterns, not proof of fraud.

#include <iostream>
#include <map>
#include <set>
#include <string>

#include "CsvLoader.h"
#include "JaccardEdges.h"

int main(int argc, char **argv) {
    const std::string path = (argc > 1) ? argv[1] : "data/reviewshield_clean.csv";
    LoadResult lr = loadReviews(path);
    if (!lr.opened) {
        std::cerr << "Cannot open " << path << "\n";
        return 1;
    }
    BipartiteGraph g = buildGraph(lr.reviews);
    std::vector<ReviewerEdge> edges = findEdges(g, 2, 0.0);

    std::cout << "File: " << path << "\n";
    std::cout << "Rows read: " << lr.rowsRead << ", skipped: " << lr.rowsSkipped << "\n";
    std::cout << "Reviewers: " << g.reviewers.size() << ", businesses: " << g.businesses.size() << "\n";
    std::cout << "Edges (shared >= 2): " << edges.size() << "\n";

    std::set<int> involved;
    std::map<int, int> sharedDist;
    int bucket[10] = {0};
    for (const ReviewerEdge &e : edges) {
        involved.insert(e.a);
        involved.insert(e.b);
        ++sharedDist[e.shared];
        int b = static_cast<int>(e.jaccard * 10.0);
        if (b > 9) b = 9;
        ++bucket[b];
    }
    std::cout << "Reviewers touching at least one edge: " << involved.size() << "\n";
    std::cout << "Edges by shared-business count:\n";
    for (const auto &kv : sharedDist) std::cout << "  shared " << kv.first << ": " << kv.second << "\n";
    std::cout << "Edges by Jaccard bucket:\n";
    for (int i = 0; i < 10; ++i)
        std::cout << "  [" << i / 10.0 << ", " << (i == 9 ? 1.0 : (i + 1) / 10.0)
                  << (i == 9 ? "]" : ")") << ": " << bucket[i] << "\n";
    return 0;
}