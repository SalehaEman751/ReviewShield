// evaluate_main.cpp
// Phase 5 evaluation. Runs the full detection pipeline, flags groups whose
// suspicion score is at least a threshold, and reports:
//
//   evaluate synthetic <rings csv> <truth csv> [threshold]
//       SYNTHETIC ONLY: precision and recall against the planted rings.
//   evaluate real <real csv> [threshold]
//       REAL ONLY: how many groups are flagged. The real data has no planted
//       rings and no fraud labels, so every flagged group is counted as a false
//       positive of the planted-ring test. It is not a claim either way about fraud.
//   evaluate planted <real csv> <rings csv> <truth csv> [threshold]
//       REAL + PLANTED SYNTHETIC, combined in memory only (no file is written):
//       do the planted rings stand out from the real groups?
//
// Threshold defaults to kDefaultFlagScore (60). A sweep over several thresholds
// is printed too. Only this program and evaluation.cpp read the ground truth.
// Flagged groups are suspicious patterns, NOT proof of fraud.

#include <iomanip>
#include <iostream>
#include <set>
#include <string>
#include <vector>

#include "CandidateGroups.h"
#include "CsvLoader.h"
#include "Evaluation.h"
#include "GroupSignals.h"
#include "Scoring.h"

namespace {

struct PipelineRun {
    std::vector<Review> reviews;
    BipartiteGraph graph;
    std::vector<SuspiciousGroup> groups;  // scored, in group_id order
};

// Same steps and defaults as rank_groups. Never sees the ground truth.
void runPipeline(PipelineRun &run) {
    run.graph = buildGraph(run.reviews);
    std::vector<CandidateGroup> cands = findCandidateGroups(run.graph, findEdges(run.graph, 2, kDefaultMinJaccard));
    ReviewIndex idx(run.graph, run.reviews);
    run.groups = computeAllSignals(cands, idx, kDefaultWindowSeconds);
    scoreAll(run.groups);
}

std::vector<std::set<std::string>> membersOf(const PipelineRun &run, const std::vector<size_t> &which) {
    std::vector<std::set<std::string>> out;
    for (size_t i : which) {
        std::set<std::string> m;
        for (int id : run.groups[i].candidate.reviewers) m.insert(run.graph.reviewers.name(id));
        out.push_back(std::move(m));
    }
    return out;
}

bool load(const std::string &path, std::vector<Review> &into) {
    LoadResult lr = loadReviews(path);
    if (!lr.opened) {
        std::cerr << "Cannot open " << path << "\n";
        return false;
    }
    std::cout << "Loaded " << path << ": " << lr.reviews.size() << " reviews (skipped " << lr.rowsSkipped << ")\n";
    into.insert(into.end(), lr.reviews.begin(), lr.reviews.end());
    return true;
}

bool loadTruth(const std::string &path, std::vector<PlantedRing> &rings) {
    GroundTruthLoad gt = loadGroundTruth(path);
    if (!gt.opened) {
        std::cerr << "Cannot open " << path << "\n";
        return false;
    }
    std::cout << "Loaded ground truth " << path << ": " << gt.rings.size() << " rings (rows skipped "
              << gt.rowsSkipped << ")\n";
    rings = std::move(gt.rings);
    return true;
}

const double kSweep[] = {30, 40, 50, 60, 70, 80, 90};

void printWithTruth(const PipelineRun &run, const std::vector<PlantedRing> &rings, double threshold) {
    std::cout << "Candidate groups: " << run.groups.size() << "\n\n";
    std::cout << "Threshold  Flagged  Matching  Precision  RingsFound  Recall  F1     MemberP  MemberR\n";
    for (double t : kSweep) {
        EvalResult e = evaluateGroups(membersOf(run, flagByScore(run.groups, t)), rings);
        std::cout << std::setw(9) << t << std::setw(9) << e.flagged << std::setw(10) << e.flaggedMatching
                  << std::setw(11) << e.precision << std::setw(9) << e.ringsDetected << "/" << std::left
                  << std::setw(3) << e.rings << std::right << std::setw(7) << e.recall << std::setw(7) << e.f1
                  << std::setw(9) << e.memberPrecision << std::setw(9) << e.memberRecall << "\n";
    }
    EvalResult e = evaluateGroups(membersOf(run, flagByScore(run.groups, threshold)), rings);
    std::cout << "\nAt threshold " << threshold << ": precision " << e.precision << " (" << e.flaggedMatching << " of "
              << e.flagged << " flagged groups match a ring), recall " << e.recall << " (" << e.ringsDetected
              << " of " << e.rings << " rings), F1 " << e.f1 << "\n";
    std::cout << "Reviewer level: " << e.memberTruePos << " ring members flagged, " << e.memberFalsePos
              << " non-ring reviewers flagged, " << e.memberFalseNeg << " ring members missed\n";

    // Which rings were missed, and the best score any group overlapping them got.
    for (const PlantedRing &ring : rings) {
        double bestOverlap = 0.0, bestScore = -1.0;
        for (const SuspiciousGroup &g : run.groups) {
            std::set<std::string> m;
            for (int id : g.candidate.reviewers) m.insert(run.graph.reviewers.name(id));
            const double ov = setJaccard(m, ring.reviewers);
            if (ov > bestOverlap) {
                bestOverlap = ov;
                bestScore = g.totalScore;
            }
        }
        const bool found = bestOverlap >= kDefaultMatchOverlap && bestScore >= threshold;
        std::cout << "  " << ring.ringId << " (" << ring.reviewers.size() << " reviewers, " << ring.businesses.size()
                  << " businesses): best group overlap " << bestOverlap << ", its score "
                  << (bestScore < 0 ? 0.0 : bestScore) << (found ? "  detected" : "  MISSED") << "\n";
    }
}

}  // namespace

int main(int argc, char **argv) {
    const std::string mode = argc > 1 ? argv[1] : "";
    int need = mode == "synthetic" ? 4 : mode == "real" ? 3 : mode == "planted" ? 5 : -1;
    if (need < 0 || argc < need) {
        std::cerr << "Usage:\n"
                     "  evaluate synthetic <rings csv> <truth csv> [threshold]\n"
                     "  evaluate real <real csv> [threshold]\n"
                     "  evaluate planted <real csv> <rings csv> <truth csv> [threshold]\n";
        return 1;
    }
    double threshold = kDefaultFlagScore;
    if (argc > need) {
        try {
            threshold = std::stod(argv[need]);
        } catch (...) {
            std::cerr << "Bad threshold: " << argv[need] << "\n";
            return 1;
        }
    }

    std::cout << std::fixed << std::setprecision(3);
    PipelineRun run;
    std::vector<PlantedRing> rings;

    if (mode == "synthetic") {
        std::cout << "=== SYNTHETIC ONLY: planted rings, measured against ground truth ===\n";
        if (!load(argv[2], run.reviews) || !loadTruth(argv[3], rings)) return 1;
        runPipeline(run);
        printWithTruth(run, rings, threshold);
    } else if (mode == "planted") {
        std::cout << "=== REAL + PLANTED SYNTHETIC (combined in memory only, files stay separate) ===\n";
        if (!load(argv[2], run.reviews) || !load(argv[3], run.reviews) || !loadTruth(argv[4], rings)) return 1;
        runPipeline(run);
        printWithTruth(run, rings, threshold);
    } else {
        std::cout << "=== REAL ONLY: no planted rings, no fraud labels ===\n";
        if (!load(argv[2], run.reviews)) return 1;
        runPipeline(run);
        std::cout << "Candidate groups: " << run.groups.size() << "\n\nThreshold  Flagged\n";
        for (double t : kSweep)
            std::cout << std::setw(9) << t << std::setw(9) << flagByScore(run.groups, t).size() << "\n";
        std::vector<size_t> f = flagByScore(run.groups, threshold);
        std::cout << "\nAt threshold " << threshold << ": " << f.size() << " of " << run.groups.size()
                  << " real groups flagged (false positives of the planted-ring test).\n";
        double top = 0.0;
        for (const SuspiciousGroup &g : run.groups) top = std::max(top, g.totalScore);
        std::cout << "Highest real score: " << top << "\n";
    }
    std::cout << "\nFlagged groups are suspicious patterns, not proof of fraud.\n";
    return 0;
}
