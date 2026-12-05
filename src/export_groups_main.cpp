// export_groups_main.cpp
// Handoff program: loads a review CSV, builds the graph, edges and candidate
// groups, and writes two CSV files for the scoring stage:
//   <prefix>_groups.csv : group_id,size,avg_jaccard,num_shared_businesses,reviewer_ids,shared_business_ids
//   <prefix>_edges.csv  : group_id,reviewer_a,reviewer_b,shared_businesses,jaccard
// IDs are the ORIGINAL strings; lists inside a cell are joined with ';'.
// Usage: export_groups <input csv> <output prefix> [minJaccard]
// minJaccard defaults to kDefaultMinJaccard (0.7). Real and synthetic files must
// be exported in separate runs. Never reads ground_truth.csv.
// Groups are suspicious patterns, NOT proof of fraud.

#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>

#include "CandidateGroups.h"
#include "CsvLoader.h"

static std::string joinIds(const std::vector<int> &ids, const IdMap &names) {
    std::string out;
    for (size_t i = 0; i < ids.size(); ++i) {
        if (i > 0) out += ';';
        out += names.name(ids[i]);
    }
    return out;
}

int main(int argc, char **argv) {
    if (argc < 3) {
        std::cerr << "Usage: export_groups <input csv> <output prefix> [minJaccard]\n";
        return 1;
    }
    const std::string input = argv[1];
    const std::string prefix = argv[2];
    double minJaccard = kDefaultMinJaccard;
    if (argc > 3) {
        try {
            minJaccard = std::stod(argv[3]);
        } catch (...) {
            std::cerr << "Bad minJaccard value: " << argv[3] << "\n";
            return 1;
        }
    }

    LoadResult lr = loadReviews(input);
    if (!lr.opened) {
        std::cerr << "Cannot open " << input << "\n";
        return 1;
    }
    BipartiteGraph g = buildGraph(lr.reviews);
    std::vector<ReviewerEdge> edges = findEdges(g, 2, minJaccard);
    std::vector<CandidateGroup> groups = findCandidateGroups(g, edges);

    // Which group does each reviewer belong to? Then bucket the edges by group.
    std::unordered_map<int, size_t> groupOf;
    for (size_t i = 0; i < groups.size(); ++i)
        for (int r : groups[i].reviewers) groupOf[r] = i;
    std::vector<std::vector<const ReviewerEdge *>> edgesOf(groups.size());
    for (const ReviewerEdge &e : edges) edgesOf[groupOf.at(e.a)].push_back(&e);

    std::ofstream gf(prefix + "_groups.csv"), ef(prefix + "_edges.csv");
    if (!gf || !ef) {
        std::cerr << "Cannot open output files with prefix " << prefix << "\n";
        return 1;
    }
    gf << "group_id,size,avg_jaccard,num_shared_businesses,reviewer_ids,shared_business_ids\n";
    ef << "group_id,reviewer_a,reviewer_b,shared_businesses,jaccard\n";
    gf << std::fixed << std::setprecision(4);
    ef << std::fixed << std::setprecision(4);

    for (size_t i = 0; i < groups.size(); ++i) {
        const CandidateGroup &c = groups[i];
        const size_t id = i + 1;
        gf << id << ',' << c.reviewers.size() << ',' << c.avgJaccard << ','
           << c.sharedBusinesses.size() << ',' << joinIds(c.reviewers, g.reviewers) << ','
           << joinIds(c.sharedBusinesses, g.businesses) << '\n';
        for (const ReviewerEdge *e : edgesOf[i])
            ef << id << ',' << g.reviewers.name(e->a) << ',' << g.reviewers.name(e->b) << ','
               << e->shared << ',' << e->jaccard << '\n';
    }

    std::cout << "Input: " << input << " (rows read " << lr.rowsRead << ", skipped " << lr.rowsSkipped << ")\n";
    std::cout << "minJaccard: " << minJaccard << "\n";
    std::cout << "Edges: " << edges.size() << ", candidate groups: " << groups.size() << "\n";
    std::cout << "Wrote " << prefix << "_groups.csv and " << prefix << "_edges.csv\n";
    return 0;
}