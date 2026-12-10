// benchmark_main.cpp
// Measures the run time of each pipeline stage on one review CSV.
// Usage: benchmark <input csv> [repeats = 5]
// Each stage is timed `repeats` times with std::chrono::steady_clock and the
// median is printed in milliseconds. Times depend on the machine, the compiler
// and the optimisation flags; report them together with those.
// Never reads ground_truth.csv.

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include "CandidateGroups.h"
#include "CsvLoader.h"
#include "GroupSignals.h"
#include "Scoring.h"

namespace {

using Clock = std::chrono::steady_clock;

double ms(Clock::time_point a, Clock::time_point b) {
    return std::chrono::duration<double, std::milli>(b - a).count();
}

double median(std::vector<double> v) {
    std::sort(v.begin(), v.end());
    const size_t n = v.size();
    return n % 2 ? v[n / 2] : (v[n / 2 - 1] + v[n / 2]) / 2.0;
}

}  // namespace

int main(int argc, char **argv) {
    if (argc < 2) {
        std::cerr << "Usage: benchmark <input csv> [repeats]\n";
        return 1;
    }
    int repeats = 5;
    if (argc > 2) {
        try {
            repeats = std::stoi(argv[2]);
        } catch (...) {
            repeats = 0;
        }
        if (repeats < 1) {
            std::cerr << "repeats must be >= 1\n";
            return 1;
        }
    }

    const char *names[] = {"load CSV", "build graph", "Jaccard edges", "groups (DSU)", "groups (BFS)",
                           "review index", "signals", "scoring", "top-10 (min-heap)", "full sort", "total (DSU path)"};
    const int stages = 11;
    std::vector<std::vector<double>> t(stages);
    size_t nReviews = 0, nEdges = 0, nGroups = 0;
    int reviewers = 0, businesses = 0;

    for (int rep = 0; rep < repeats; ++rep) {
        Clock::time_point c0 = Clock::now();
        LoadResult lr = loadReviews(argv[1]);
        Clock::time_point c1 = Clock::now();
        if (!lr.opened) {
            std::cerr << "Cannot open " << argv[1] << "\n";
            return 1;
        }
        BipartiteGraph g = buildGraph(lr.reviews);
        Clock::time_point c2 = Clock::now();
        std::vector<ReviewerEdge> edges = findEdges(g, 2, kDefaultMinJaccard);
        Clock::time_point c3 = Clock::now();
        std::vector<CandidateGroup> groups = findCandidateGroups(g, edges);
        Clock::time_point c4 = Clock::now();
        std::vector<CandidateGroup> bfs = findCandidateGroupsBfs(g, edges);
        Clock::time_point c5 = Clock::now();
        ReviewIndex idx(g, lr.reviews);
        Clock::time_point c6 = Clock::now();
        std::vector<SuspiciousGroup> sg = computeAllSignals(groups, idx, kDefaultWindowSeconds);
        Clock::time_point c7 = Clock::now();
        scoreAll(sg);
        Clock::time_point c8 = Clock::now();
        std::vector<size_t> top = topKByHeap(sg, 10);
        Clock::time_point c9 = Clock::now();
        std::vector<size_t> all = rankAllBySort(sg);
        Clock::time_point c10 = Clock::now();

        t[0].push_back(ms(c0, c1));
        t[1].push_back(ms(c1, c2));
        t[2].push_back(ms(c2, c3));
        t[3].push_back(ms(c3, c4));
        t[4].push_back(ms(c4, c5));
        t[5].push_back(ms(c5, c6));
        t[6].push_back(ms(c6, c7));
        t[7].push_back(ms(c7, c8));
        t[8].push_back(ms(c8, c9));
        t[9].push_back(ms(c9, c10));
        // total skips the BFS check and the full sort (not needed for top-k output)
        t[10].push_back(ms(c0, c10) - ms(c4, c5) - ms(c9, c10));

        nReviews = lr.reviews.size();
        reviewers = g.reviewers.size();
        businesses = g.businesses.size();
        nEdges = edges.size();
        nGroups = groups.size();
        if (top.empty() && !all.empty()) std::cerr << "unexpected empty top-k\n";
    }

    std::cout << "Input: " << argv[1] << "\n";
    std::cout << "Reviews " << nReviews << ", reviewers " << reviewers << ", businesses " << businesses
              << ", edges " << nEdges << ", candidate groups " << nGroups << "\n";
    std::cout << "Median of " << repeats << " runs, milliseconds:\n";
    std::cout << std::fixed << std::setprecision(3);
    for (int i = 0; i < stages; ++i)
        std::cout << "  " << std::left << std::setw(20) << names[i] << std::right << std::setw(10) << median(t[i]) << "\n";
    return 0;
}
