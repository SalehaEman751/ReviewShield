// signals_stats_main.cpp
// Prints a summary of the timing and rating signals for every candidate group
// in one review CSV. Run real and synthetic files separately.
// Usage: signals_stats <input csv> [window hours = 24] [minJaccard = 0.7]
// Never reads ground_truth.csv. Signals are suspicious patterns, NOT proof of fraud.

#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include "CandidateGroups.h"
#include "CsvLoader.h"
#include "GroupSignals.h"

// Counts score values in five buckets: [0,0.2) [0.2,0.4) [0.4,0.6) [0.6,0.8) [0.8,1.0]
static void printBuckets(const char *label, const std::vector<double> &values) {
    int bucket[5] = {0, 0, 0, 0, 0};
    for (double v : values) {
        int i = static_cast<int>(v * 5.0);
        if (i > 4) i = 4;
        if (i < 0) i = 0;
        ++bucket[i];
    }
    std::cout << label << "  [0,.2):" << bucket[0] << "  [.2,.4):" << bucket[1] << "  [.4,.6):" << bucket[2]
              << "  [.6,.8):" << bucket[3] << "  [.8,1]:" << bucket[4] << "\n";
}

int main(int argc, char **argv) {
    if (argc < 2) {
        std::cerr << "Usage: signals_stats <input csv> [window hours] [minJaccard]\n";
        return 1;
    }
    const std::string input = argv[1];
    double windowHours = 24.0, minJaccard = kDefaultMinJaccard;
    try {
        if (argc > 2) windowHours = std::stod(argv[2]);
        if (argc > 3) minJaccard = std::stod(argv[3]);
    } catch (...) {
        std::cerr << "Bad number in arguments\n";
        return 1;
    }
    if (!(windowHours >= 0.0 && windowHours <= 876000.0)) {  // also rejects NaN; 100 years max
        std::cerr << "Window hours must be 0 to 876000\n";
        return 1;
    }
    const int64_t windowSeconds = static_cast<int64_t>(windowHours * 3600.0);

    LoadResult lr = loadReviews(input);
    if (!lr.opened) {
        std::cerr << "Cannot open " << input << "\n";
        return 1;
    }
    BipartiteGraph g = buildGraph(lr.reviews);
    std::vector<CandidateGroup> groups = findCandidateGroups(g, findEdges(g, 2, minJaccard));
    ReviewIndex idx(g, lr.reviews);
    std::vector<SuspiciousGroup> sigs = computeAllSignals(groups, idx, windowSeconds);

    // Context for the timing signal: how many businesses have ANY two reviews
    // (by anyone, not only group members) inside one window?
    std::vector<std::vector<int64_t>> timesOf(static_cast<size_t>(g.businesses.size()));
    for (const Review &r : lr.reviews) timesOf[static_cast<size_t>(g.businesses.find(r.businessId))].push_back(r.timestamp);
    int bizWithAnyBurst = 0;
    for (const auto &t : timesOf)
        if (maxInWindow(t, windowSeconds) >= 2) ++bizWithAnyBurst;

    int withBurst = 0, fullBurst = 0, identicalRatings = 0;
    std::vector<double> timing, rating;
    for (const SuspiciousGroup &s : sigs) {
        timing.push_back(s.timingScore);
        rating.push_back(s.ratingScore);
        if (s.burstBusinesses > 0) ++withBurst;
        if (!s.businesses.empty() && s.burstBusinesses == static_cast<int>(s.businesses.size())) ++fullBurst;
        if (s.ratingScore > 1.0 - 1e-9) ++identicalRatings;
    }

    std::cout << std::fixed << std::setprecision(3);
    std::cout << "Input: " << input << " (rows read " << lr.rowsRead << ", skipped " << lr.rowsSkipped
              << ", duplicate pairs ignored " << idx.duplicatesIgnored() << ")\n";
    std::cout << "minJaccard: " << minJaccard << ", window: " << windowHours << " h\n";
    std::cout << "Businesses with any 2 reviews (any reviewers) inside one window: " << bizWithAnyBurst << " of "
              << g.businesses.size() << "\n";
    std::cout << "Candidate groups: " << sigs.size() << "\n";
    std::cout << "Groups with a burst on at least one shared business: " << withBurst << "\n";
    std::cout << "Groups with a burst on every shared business: " << fullBurst << "\n";
    std::cout << "Groups whose members gave identical stars on every shared business: " << identicalRatings << "\n";
    printBuckets("Timing score:", timing);
    printBuckets("Rating score:", rating);
    std::cout << "These are suspicious patterns, not proof of fraud.\n";
    return 0;
}
