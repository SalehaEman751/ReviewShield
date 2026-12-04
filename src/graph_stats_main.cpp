// graph_stats_main.cpp
// Temporary entry point: loads a review CSV, builds the bipartite graph and
// prints statistics. Usage: graph_stats <csv path>
// Defaults to the REAL dataset. Pass data/synthetic_rings.csv to check the
// synthetic file on its own (real and synthetic data are never merged here).
// It never reads ground_truth.csv.

#include <iostream>
#include <string>

#include "BipartiteGraph.h"
#include "CsvLoader.h"

static void printDegrees(const std::string &label, const DegreeSummary &d) {
    std::cout << label << " degree: min " << d.minDegree << ", max " << d.maxDegree
              << ", avg " << d.avgDegree << "\n";
}

// Number of nodes whose degree is at least `k`.
static long countAtLeast(const DegreeSummary &d, int k) {
    long total = 0;
    for (const auto &kv : d.distribution)
        if (kv.first >= k) total += kv.second;
    return total;
}

int main(int argc, char **argv) {
    const std::string path = (argc > 1) ? argv[1] : "data/reviewshield_clean.csv";

    LoadResult lr = loadReviews(path);
    if (!lr.opened) {
        std::cerr << "Cannot open " << path << "\n";
        return 1;
    }
    std::cout << "File: " << path << "\n";
    std::cout << "Rows read: " << lr.rowsRead << ", skipped: " << lr.rowsSkipped
              << ", valid reviews: " << lr.reviews.size() << "\n";

    BipartiteGraph g = buildGraph(lr.reviews);
    GraphStats st = computeStats(g);

    std::cout << "Reviewers: " << st.reviewerCount << "\n";
    std::cout << "Businesses: " << st.businessCount << "\n";
    std::cout << "Edges (distinct reviewer-business pairs): " << st.edgeCount << "\n";
    std::cout << "Duplicate pairs ignored: " << g.duplicatePairsIgnored << "\n";
    printDegrees("Reviewer", st.reviewerDegrees);
    printDegrees("Business", st.businessDegrees);
    std::cout << "Reviewers with >= 2 businesses: " << countAtLeast(st.reviewerDegrees, 2) << "\n";
    std::cout << "Reviewers with >= 3 businesses: " << countAtLeast(st.reviewerDegrees, 3) << "\n";
    std::cout << "Reviewers with >= 5 businesses: " << countAtLeast(st.reviewerDegrees, 5) << "\n";
    return 0;
}