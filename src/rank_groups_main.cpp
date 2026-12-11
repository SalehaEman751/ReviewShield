// rank_groups_main.cpp
// End-to-end command-line version: load -> graph -> edges -> candidate groups
// -> timing and rating signals -> suspicion score -> top-k (min-heap) -> print.
// Usage: rank_groups <input csv> [top k = 10] [window hours = 24] [minJaccard = 0.7]
// group_id is the same as in export_groups output for the same file and minJaccard.
// Run real and synthetic files separately. Never reads ground_truth.csv.
// Ranked groups are suspicious patterns, NOT proof of fraud.

#include <cstdint>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include "CandidateGroups.h"
#include "CsvLoader.h"
#include "GroupSignals.h"
#include "Scoring.h"

// Seconds since 1970 (UTC) -> "YYYY-MM-DD HH:MM" (UTC).
static std::string formatTime(int64_t t) {
    // days-to-civil (Howard Hinnant), avoids platform-specific gmtime variants
    int64_t days = t / 86400, secs = t % 86400;
    if (secs < 0) {
        secs += 86400;
        --days;
    }
    days += 719468;
    const int64_t era = (days >= 0 ? days : days - 146096) / 146097;
    const int64_t doe = days - era * 146097;
    const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const int64_t mp = (5 * doy + 2) / 153;
    const int64_t d = doy - (153 * mp + 2) / 5 + 1;
    const int64_t m = mp < 10 ? mp + 3 : mp - 9;
    const int64_t y = yoe + era * 400 + (m <= 2 ? 1 : 0);
    char buf[96];
    std::snprintf(buf, sizeof buf, "%04lld-%02lld-%02lld %02lld:%02lld", static_cast<long long>(y),
                  static_cast<long long>(m), static_cast<long long>(d), static_cast<long long>(secs / 3600),
                  static_cast<long long>((secs % 3600) / 60));
    return buf;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        std::cerr << "Usage: rank_groups <input csv> [top k] [window hours] [minJaccard]\n";
        return 1;
    }
    const std::string input = argv[1];
    long k = 10;
    double windowHours = 24.0, minJaccard = kDefaultMinJaccard;
    try {
        if (argc > 2) k = std::stol(argv[2]);
        if (argc > 3) windowHours = std::stod(argv[3]);
        if (argc > 4) minJaccard = std::stod(argv[4]);
    } catch (...) {
        std::cerr << "Bad number in arguments\n";
        return 1;
    }
    if (k < 1 || !(windowHours >= 0.0 && windowHours <= 876000.0)) {  // also rejects NaN; 100 years max
        std::cerr << "top k must be >= 1 and window hours 0 to 876000\n";
        return 1;
    }

    LoadResult lr = loadReviews(input);
    if (!lr.opened) {
        std::cerr << "Cannot open " << input << "\n";
        return 1;
    }
    BipartiteGraph g = buildGraph(lr.reviews);
    std::vector<CandidateGroup> groups = findCandidateGroups(g, findEdges(g, 2, minJaccard));
    ReviewIndex idx(g, lr.reviews);
    std::vector<SuspiciousGroup> sg =
        computeAllSignals(groups, idx, static_cast<int64_t>(windowHours * 3600.0));
    scoreAll(sg);
    std::vector<size_t> top = topKByHeap(sg, static_cast<size_t>(k));

    std::cout << "ReviewShield ranked groups. A ranked group is a suspicious pattern, not proof of fraud.\n";
    std::cout << "Input: " << input << " (rows read " << lr.rowsRead << ", skipped " << lr.rowsSkipped << ")\n";
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "minJaccard " << minJaccard << ", window " << windowHours << " h, candidate groups " << sg.size()
              << ", showing top " << top.size() << "\n\n";

    std::cout << std::left << std::setw(5) << "Rank" << std::setw(7) << "Group" << std::setw(7) << "Score"
              << std::setw(6) << "Size" << std::setw(8) << "Shared" << std::setw(9) << "Jaccard" << std::setw(8)
              << "Timing" << "Rating\n";
    for (size_t r = 0; r < top.size(); ++r) {
        const SuspiciousGroup &s = sg[top[r]];
        std::cout << std::setw(5) << r + 1 << std::setw(7) << top[r] + 1 << std::setw(7) << s.totalScore
                  << std::setw(6) << s.candidate.reviewers.size() << std::setw(8)
                  << s.candidate.sharedBusinesses.size() << std::setw(9) << s.candidate.avgJaccard << std::setw(8)
                  << s.timingScore << s.ratingScore << "\n";
    }

    for (size_t r = 0; r < top.size(); ++r) {
        const SuspiciousGroup &s = sg[top[r]];
        std::cout << "\n#" << r + 1 << "  group " << top[r] + 1 << "  score " << s.totalScore << "\n";
        std::cout << "  Reason: " << s.reason << "\n";
        std::cout << "  Reviewers:";
        for (int id : s.candidate.reviewers) std::cout << ' ' << g.reviewers.name(id);
        std::cout << "\n";
        for (const BusinessSignal &b : s.businesses) {
            std::cout << "  " << g.businesses.name(b.business) << ": " << b.reviewCount << " reviews, stars mean "
                      << b.meanStars << " sd " << b.starsStdDev << ", max " << b.maxInWindow << " in one window";
            if (b.maxInWindow >= 2)
                std::cout << " (" << formatTime(b.windowStart) << " to " << formatTime(b.windowEnd) << " UTC)";
            std::cout << "\n";
        }
    }
    return 0;
}
