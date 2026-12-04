// CandidateGroup.h
// A candidate group is a set of reviewers connected by shared businesses.
// It is a suspicious pattern to be scored later, NOT proof of fraud.
// Entries are integer IDs assigned by the ID-mapping step (next branch).

#pragma once

#include <vector>

struct CandidateGroup {
    std::vector<int> reviewers;         // reviewer IDs in the group
    std::vector<int> sharedBusinesses;  // business IDs reviewed by group members
    double avgJaccard = 0.0;            // average Jaccard similarity of connected pairs
};