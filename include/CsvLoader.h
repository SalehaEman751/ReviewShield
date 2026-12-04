// CsvLoader.h
// Loads a ReviewShield review CSV (real or synthetic) into Review structs.
// Columns: review_id,user_id,business_id,stars,review_date
// Bad rows are skipped and counted; they never crash the program.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "Review.h"

struct LoadResult {
    bool opened = false;          // false if the file could not be opened
    std::vector<Review> reviews;  // valid rows, in file order
    long rowsRead = 0;            // non-blank data rows seen (header excluded)
    long rowsSkipped = 0;         // rows rejected as malformed
};

// "YYYY-MM-DD HH:MM:SS" -> seconds since 1970-01-01 00:00:00 UTC.
// Returns false if the text is malformed or not a real calendar date/time.
bool parseTimestamp(const std::string &text, int64_t &out);

// Reads the whole CSV at `path`. Does not read ground_truth.csv (it has a
// different format and the detection pipeline must never use it).
LoadResult loadReviews(const std::string &path);