// evaluation.cpp
// Precision and recall against planted rings. See Evaluation.h.

#include "Evaluation.h"

#include <algorithm>
#include <fstream>
#include <map>

namespace {

std::string trim(const std::string &s) {
    const char *ws = " \t\r\n";
    const size_t b = s.find_first_not_of(ws);
    if (b == std::string::npos) return "";
    const size_t e = s.find_last_not_of(ws);
    return s.substr(b, e - b + 1);
}

std::vector<std::string> splitComma(const std::string &line) {
    std::vector<std::string> out(1);
    for (char c : line) {
        if (c == ',') out.emplace_back();
        else out.back() += c;
    }
    for (std::string &f : out) f = trim(f);
    return out;
}

double ratio(double num, double den) { return den > 0.0 ? num / den : 0.0; }

}  // namespace

GroundTruthLoad loadGroundTruth(const std::string &path) {
    GroundTruthLoad res;
    std::ifstream in(path);
    if (!in) return res;
    res.opened = true;

    std::map<std::string, PlantedRing> byId;  // sorted by ring ID
    std::string line;
    bool header = true;
    while (std::getline(in, line)) {
        if (header) {  // ring_id,user_id,business_id
            header = false;
            continue;
        }
        if (trim(line).empty()) continue;
        ++res.rowsRead;
        std::vector<std::string> f = splitComma(line);
        if (f.size() != 3 || f[0].empty() || f[1].empty() || f[2].empty()) {
            ++res.rowsSkipped;
            continue;
        }
        PlantedRing &ring = byId[f[0]];
        ring.ringId = f[0];
        ring.reviewers.insert(f[1]);
        ring.businesses.insert(f[2]);
    }
    for (auto &kv : byId) res.rings.push_back(std::move(kv.second));
    return res;
}

double setJaccard(const std::set<std::string> &a, const std::set<std::string> &b) {
    if (a.empty() && b.empty()) return 0.0;
    size_t inter = 0;
    for (const std::string &x : a)
        if (b.count(x)) ++inter;
    return static_cast<double>(inter) / static_cast<double>(a.size() + b.size() - inter);
}

EvalResult evaluateGroups(const std::vector<std::set<std::string>> &flaggedMembers,
                          const std::vector<PlantedRing> &rings, double minOverlap) {
    EvalResult r;
    r.flagged = static_cast<int>(flaggedMembers.size());
    r.rings = static_cast<int>(rings.size());

    std::vector<char> ringHit(rings.size(), 0);
    for (const std::set<std::string> &grp : flaggedMembers) {
        bool matched = false;
        for (size_t i = 0; i < rings.size(); ++i) {
            if (setJaccard(grp, rings[i].reviewers) >= minOverlap) {
                matched = true;
                ringHit[i] = 1;
            }
        }
        if (matched) ++r.flaggedMatching;
    }
    r.ringsDetected = static_cast<int>(std::count(ringHit.begin(), ringHit.end(), 1));
    r.precision = ratio(r.flaggedMatching, r.flagged);
    r.recall = ratio(r.ringsDetected, r.rings);
    r.f1 = ratio(2.0 * r.precision * r.recall, r.precision + r.recall);

    // reviewer level
    std::set<std::string> ringMembers, flaggedSet;
    for (const PlantedRing &ring : rings) ringMembers.insert(ring.reviewers.begin(), ring.reviewers.end());
    for (const auto &grp : flaggedMembers) flaggedSet.insert(grp.begin(), grp.end());
    for (const std::string &m : flaggedSet) {
        if (ringMembers.count(m)) ++r.memberTruePos;
        else ++r.memberFalsePos;
    }
    for (const std::string &m : ringMembers)
        if (!flaggedSet.count(m)) ++r.memberFalseNeg;
    r.memberPrecision = ratio(static_cast<double>(r.memberTruePos), static_cast<double>(r.memberTruePos + r.memberFalsePos));
    r.memberRecall = ratio(static_cast<double>(r.memberTruePos), static_cast<double>(r.memberTruePos + r.memberFalseNeg));
    return r;
}

std::vector<size_t> flagByScore(const std::vector<SuspiciousGroup> &groups, double threshold) {
    std::vector<size_t> out;
    for (size_t i = 0; i < groups.size(); ++i)
        if (groups[i].totalScore >= threshold) out.push_back(i);
    return out;
}
