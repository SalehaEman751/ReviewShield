// test_group_signals.cpp
// Tests for the sliding window, populationStdDev, ReviewIndex and computeSignals.

#include <cmath>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

#include "CandidateGroups.h"
#include "GroupSignals.h"

static int failures = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::cerr << "FAIL line " << __LINE__ << ": " #cond "\n";            \
            ++failures;                                                          \
        }                                                                        \
    } while (0)

static const int64_t H = 3600;  // one hour in seconds

static Review R(const std::string &user, const std::string &biz, double stars, int64_t t) {
    Review r;
    r.userId = user;
    r.businessId = biz;
    r.stars = stars;
    r.timestamp = t;
    return r;
}

static bool near(double x, double y) { return std::fabs(x - y) < 1e-9; }

int main() {
    // --- maxInWindow ---
    int64_t s = -1, e = -1;
    CHECK(maxInWindow({}, 24 * H, &s, &e) == 0);
    CHECK(maxInWindow({5}, 24 * H, &s, &e) == 1 && s == 5 && e == 5);
    // unsorted input; 0,1h,2h fit in 2h; 100h is far away
    CHECK(maxInWindow({100 * H, 2 * H, 0, 1 * H}, 2 * H, &s, &e) == 3 && s == 0 && e == 2 * H);
    // boundary is inclusive: exactly windowSeconds apart still counts
    CHECK(maxInWindow({0, 24 * H}, 24 * H) == 2);
    CHECK(maxInWindow({0, 24 * H + 1}, 24 * H) == 1);
    // the densest window is the later one
    CHECK(maxInWindow({0, 50 * H, 51 * H, 52 * H, 53 * H}, 3 * H, &s, &e) == 4 && s == 50 * H && e == 53 * H);
    // identical timestamps, zero window
    CHECK(maxInWindow({7, 7, 7}, 0) == 3);
    CHECK(maxInWindow({1, 2}, -1) == 0);  // invalid window

    // --- populationStdDev ---
    CHECK(near(populationStdDev({}), 0.0));
    CHECK(near(populationStdDev({4.0}), 0.0));
    CHECK(near(populationStdDev({5.0, 5.0, 5.0}), 0.0));
    CHECK(near(populationStdDev({1.0, 5.0}), 2.0));
    CHECK(near(populationStdDev({2.0, 4.0, 4.0, 4.0, 5.0, 5.0, 7.0, 9.0}), 2.0));

    // --- a small graph with two groups ---
    // Ring group A,B,C: all reviewed X1 and X2.
    //   X1: posted within 3 hours, all 5 stars          -> burst 3/3, rating sim 1
    //   X2: A and B 2 hours apart, C 10 days later; 1,1,5 stars -> burst 2/3
    // Pair D,E: reviewed Z1 and Z2 a year apart with 1 and 5 stars -> no burst, rating sim 0
    const int64_t T = 1600000000;
    std::vector<Review> reviews = {
        R("A", "X1", 5, T), R("B", "X1", 5, T + 1 * H), R("C", "X1", 5, T + 3 * H),
        R("A", "X2", 1, T + 100 * H), R("B", "X2", 1, T + 102 * H), R("C", "X2", 5, T + 340 * H),
        R("D", "Z1", 1, T), R("E", "Z1", 5, T + 365 * 24 * H),
        R("D", "Z2", 1, T), R("E", "Z2", 5, T + 365 * 24 * H),
        R("F", "X1", 3, T)};  // F has one review: never in a group
    BipartiteGraph g = buildGraph(reviews);
    std::vector<CandidateGroup> groups = findCandidateGroups(g, findEdges(g, 2, 0.7));
    CHECK(groups.size() == 2);

    ReviewIndex idx(g, reviews);
    CHECK(idx.duplicatesIgnored() == 0);
    const int a = g.reviewers.find("A"), x1 = g.businesses.find("X1");
    CHECK(idx.find(a, x1) != nullptr && idx.find(a, x1)->stars == 5.0);
    CHECK(idx.find(g.reviewers.find("D"), x1) == nullptr);

    std::vector<SuspiciousGroup> sigs = computeAllSignals(groups, idx);
    CHECK(sigs.size() == groups.size());
    if (sigs.size() == 2) {
        const SuspiciousGroup &ring = sigs[0];  // largest group first
        CHECK(ring.candidate.reviewers.size() == 3);
        CHECK(ring.windowSeconds == kDefaultWindowSeconds);
        CHECK(ring.businesses.size() == 2);
        CHECK(ring.burstBusinesses == 2);
        if (ring.businesses.size() == 2) {
            const BusinessSignal &b1 = ring.businesses[0];  // X1 (business ID 0)
            CHECK(b1.business == x1);
            CHECK(b1.reviewCount == 3 && b1.maxInWindow == 3);
            CHECK(b1.windowStart == T && b1.windowEnd == T + 3 * H);
            CHECK(near(b1.burstFraction, 1.0));
            CHECK(near(b1.meanStars, 5.0) && near(b1.starsStdDev, 0.0) && near(b1.starsRange, 0.0));
            CHECK(near(b1.ratingSimilarity, 1.0));

            const BusinessSignal &b2 = ring.businesses[1];  // X2
            CHECK(b2.maxInWindow == 2);
            CHECK(near(b2.burstFraction, 2.0 / 3.0));
            CHECK(near(b2.starsRange, 4.0));
            const double sd = populationStdDev({1.0, 1.0, 5.0});
            CHECK(near(b2.ratingSimilarity, 1.0 - sd / 2.0));
            CHECK(near(ring.timingScore, (1.0 + 2.0 / 3.0) / 2.0));
            CHECK(near(ring.ratingScore, (1.0 + 1.0 - sd / 2.0) / 2.0));
        }
        CHECK(near(ring.totalScore, 0.0) && ring.reason.empty());  // left for scoring

        const SuspiciousGroup &pair = sigs[1];
        CHECK(pair.burstBusinesses == 0);
        CHECK(near(pair.timingScore, 0.0));
        CHECK(near(pair.ratingScore, 0.0));  // 1 vs 5 stars: std dev 2
        // with a window longer than a year the same pair does burst
        SuspiciousGroup wide = computeSignals(groups[1], idx, 400 * 24 * H);
        CHECK(wide.burstBusinesses == 2 && near(wide.timingScore, 1.0));
    }

    // --- duplicate (reviewer, business) rows: latest kept ---
    std::vector<Review> dup = {R("P", "Q", 2, 100), R("P", "Q", 4, 200), R("P", "Q", 3, 150)};
    BipartiteGraph dg = buildGraph(dup);
    ReviewIndex didx(dg, dup);
    CHECK(didx.duplicatesIgnored() == 2);
    CHECK(didx.find(0, 0) && didx.find(0, 0)->timestamp == 200 && didx.find(0, 0)->stars == 4.0);

    // --- edge cases ---
    CHECK(computeAllSignals({}, idx).empty());
    CandidateGroup empty;
    SuspiciousGroup es = computeSignals(empty, idx);
    CHECK(es.businesses.empty() && near(es.timingScore, 0.0) && near(es.ratingScore, 0.0));

    if (failures == 0) {
        std::cout << "All tests passed.\n";
        return 0;
    }
    std::cout << failures << " check(s) failed.\n";
    return 1;
}
