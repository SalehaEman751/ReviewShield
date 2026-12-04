// ring_generator.cpp
// ReviewShield: plants SYNTHETIC coordinated reviewer rings for evaluation.
//
// Reads the real, cleaned review CSV (to learn the business IDs and each
// business's real date range) and writes:
//   1. synthetic_rings.csv : planted reviews, same 5 columns as the real data
//   2. ground_truth.csv    : ring_id,user_id,business_id (one row per planted review)
//
// The detection pipeline must NEVER read ground_truth.csv; only the
// evaluation code does.
//
// Build:  g++ -std=c++17 -O2 -Wall -Wextra tools/ring_generator.cpp -o build/ring_generator
// Run:    ./build/ring_generator --input data/reviewshield_clean.csv
//             --out data/synthetic_rings.csv --truth data/ground_truth.csv --seed 42
//         (put all options on one line)

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <vector>

// ---------- date helpers (UTC, no timezone surprises) ----------

// Days since 1970-01-01 for a civil date (Howard Hinnant's algorithm).
static int64_t daysFromCivil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<int64_t>(doe) - 719468;
}

static void civilFromDays(int64_t z, int &y, unsigned &m, unsigned &d) {
    z += 719468;
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    y = static_cast<int>(yoe) + static_cast<int>(era) * 400;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    d = doy - (153 * mp + 2) / 5 + 1;
    m = mp + (mp < 10 ? 3 : -9);
    y += (m <= 2);
}

// "YYYY-MM-DD HH:MM:SS" -> seconds since epoch. Returns false on bad input.
static bool parseDate(const std::string &s, int64_t &out) {
    int Y, M, D, h, mi, sec;
    if (std::sscanf(s.c_str(), "%d-%d-%d %d:%d:%d", &Y, &M, &D, &h, &mi, &sec) != 6) return false;
    out = daysFromCivil(Y, static_cast<unsigned>(M), static_cast<unsigned>(D)) * 86400 + h * 3600 + mi * 60 + sec;
    return true;
}

static std::string formatDate(int64_t t) {
    int64_t days = t / 86400;
    int64_t rem = t % 86400;
    if (rem < 0) { rem += 86400; --days; }
    int y; unsigned m, d;
    civilFromDays(days, y, m, d);
    char buf[32];
    std::snprintf(buf, sizeof buf, "%04d-%02u-%02u %02d:%02d:%02d", y, m, d,
                  static_cast<int>(rem / 3600), static_cast<int>((rem % 3600) / 60), static_cast<int>(rem % 60));
    return buf;
}

// ---------- config ----------

struct Config {
    std::string input = "data/reviewshield_clean.csv";
    std::string out = "data/synthetic_rings.csv";
    std::string truth = "data/ground_truth.csv";
    unsigned seed = 42;
    int rings = 8;
    int minMembers = 4, maxMembers = 8;
    int minBiz = 3, maxBiz = 6;
    int windowHours = 6;
};

static void usage() {
    std::cerr << "Usage: ring_generator [--input F] [--out F] [--truth F] [--seed N]\n"
                 "                      [--rings N] [--min-members N] [--max-members N]\n"
                 "                      [--min-biz N] [--max-biz N] [--window-hours N]\n";
}

static bool parseArgs(int argc, char **argv, Config &c) {
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&](std::string &v) {
            if (i + 1 >= argc) return false;
            v = argv[++i];
            return true;
        };
        std::string v;
        if (a == "--help" || a == "-h") return false;
        if (!next(v)) { std::cerr << "Missing value for " << a << "\n"; return false; }
        if (a == "--input") c.input = v;
        else if (a == "--out") c.out = v;
        else if (a == "--truth") c.truth = v;
        else if (a == "--seed") c.seed = static_cast<unsigned>(std::stoul(v));
        else if (a == "--rings") c.rings = std::stoi(v);
        else if (a == "--min-members") c.minMembers = std::stoi(v);
        else if (a == "--max-members") c.maxMembers = std::stoi(v);
        else if (a == "--min-biz") c.minBiz = std::stoi(v);
        else if (a == "--max-biz") c.maxBiz = std::stoi(v);
        else if (a == "--window-hours") c.windowHours = std::stoi(v);
        else { std::cerr << "Unknown option " << a << "\n"; return false; }
    }
    if (c.rings < 1 || c.minMembers < 2 || c.maxMembers < c.minMembers ||
        c.minBiz < 1 || c.maxBiz < c.minBiz || c.windowHours < 1) {
        std::cerr << "Invalid parameter values.\n";
        return false;
    }
    return true;
}

// ---------- main ----------

struct BizRange { int64_t lo, hi; };
struct PlantedReview { std::string id, user, biz; int stars; int64_t t; int ring; };

int main(int argc, char **argv) {
    Config cfg;
    if (!parseArgs(argc, argv, cfg)) { usage(); return 1; }

    // 1. Read the real CSV: collect each business's real date range.
    std::ifstream in(cfg.input);
    if (!in) { std::cerr << "Cannot open input: " << cfg.input << "\n"; return 1; }
    std::string line;
    std::getline(in, line);  // header
    std::map<std::string, BizRange> ranges;  // ordered => deterministic iteration
    long rows = 0, bad = 0;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        std::vector<std::string> f;
        std::stringstream ss(line);
        std::string cell;
        while (std::getline(ss, cell, ',')) f.push_back(cell);
        int64_t t;
        if (f.size() != 5 || !parseDate(f[4], t)) { ++bad; continue; }
        ++rows;
        auto it = ranges.find(f[2]);
        if (it == ranges.end()) ranges[f[2]] = {t, t};
        else { it->second.lo = std::min(it->second.lo, t); it->second.hi = std::max(it->second.hi, t); }
    }
    std::cerr << "Read " << rows << " rows, " << ranges.size() << " businesses (" << bad << " bad rows skipped)\n";

    // Keep only businesses whose date range is wider than the ring window.
    const int64_t windowSec = static_cast<int64_t>(cfg.windowHours) * 3600;
    std::vector<std::string> bizIds;
    for (auto &kv : ranges)
        if (kv.second.hi - kv.second.lo > windowSec) bizIds.push_back(kv.first);
    if (static_cast<int>(bizIds.size()) < cfg.maxBiz) {
        std::cerr << "Not enough usable businesses (" << bizIds.size() << ").\n";
        return 1;
    }

    // 2. Plant the rings.
    std::mt19937 rng(cfg.seed);
    auto randInt = [&](int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); };
    auto randTime = [&](int64_t lo, int64_t hi) { return std::uniform_int_distribution<int64_t>(lo, hi)(rng); };

    std::vector<PlantedReview> planted;
    int reviewCounter = 0;
    for (int r = 1; r <= cfg.rings; ++r) {
        const int members = randInt(cfg.minMembers, cfg.maxMembers);
        const int nBiz = randInt(cfg.minBiz, cfg.maxBiz);

        // Pick nBiz distinct businesses (partial shuffle).
        std::vector<std::string> pool = bizIds;
        std::shuffle(pool.begin(), pool.end(), rng);
        pool.resize(nBiz);

        // Promote (5 stars) or demote (1 star) campaign.
        const int base = randInt(0, 1) ? 5 : 1;

        // One posting time-slot per business, inside that business's real date range.
        std::vector<int64_t> anchor(nBiz);
        for (int b = 0; b < nBiz; ++b) {
            const BizRange &br = ranges[pool[b]];
            anchor[b] = randTime(br.lo, br.hi - windowSec);
        }

        for (int u = 1; u <= members; ++u) {
            char uid[32];
            std::snprintf(uid, sizeof uid, "SYN_R%02d_U%02d", r, u);
            for (int b = 0; b < nBiz; ++b) {
                int stars = base;
                const int roll = randInt(0, 99);  // ~70% exact, ~30% off by one
                if (roll >= 70) stars += (base == 5 ? -1 : 1);
                char rid[32];
                std::snprintf(rid, sizeof rid, "SYN_REV_%05d", ++reviewCounter);
                planted.push_back({rid, uid, pool[b], stars, anchor[b] + randTime(0, windowSec), r});
            }
        }
    }

    // 3. Write outputs (sorted by time for readability; ties by review id).
    std::sort(planted.begin(), planted.end(), [](const PlantedReview &a, const PlantedReview &b) {
        return a.t != b.t ? a.t < b.t : a.id < b.id;
    });

    std::ofstream out(cfg.out), truth(cfg.truth);
    if (!out || !truth) { std::cerr << "Cannot open output files.\n"; return 1; }
    out << "review_id,user_id,business_id,stars,review_date\n";
    truth << "ring_id,user_id,business_id\n";
    for (const auto &p : planted) {
        out << p.id << ',' << p.user << ',' << p.biz << ',' << p.stars << ".0," << formatDate(p.t) << '\n';
        char ring[16];
        std::snprintf(ring, sizeof ring, "RING_%02d", p.ring);
        truth << ring << ',' << p.user << ',' << p.biz << '\n';
    }

    std::cerr << "Planted " << cfg.rings << " rings, " << planted.size() << " reviews (seed " << cfg.seed
              << ")\nWrote " << cfg.out << " and " << cfg.truth << "\n";
    return 0;
}
