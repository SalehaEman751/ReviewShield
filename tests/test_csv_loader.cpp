// test_csv_loader.cpp
// Tests for the CSV loader. Run from the project root (it uses relative paths).

#include <cstdint>
#include <iostream>
#include <string>

#include "CsvLoader.h"

static int failures = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::cerr << "FAIL line " << __LINE__ << ": " #cond "\n";            \
            ++failures;                                                          \
        }                                                                        \
    } while (0)

int main() {
    // --- parseTimestamp ---
    int64_t t = -1;
    CHECK(parseTimestamp("1970-01-01 00:00:00", t) && t == 0);
    CHECK(parseTimestamp("2000-01-01 00:00:00", t) && t == 946684800);
    CHECK(parseTimestamp("2020-01-15 10:30:00", t) && t == 1579084200);
    CHECK(parseTimestamp("2016-02-29 00:00:00", t));
    CHECK(!parseTimestamp("2019-02-29 10:00:00", t));
    CHECK(!parseTimestamp("2020-13-01 10:00:00", t));
    CHECK(!parseTimestamp("2020-01-15 24:00:00", t));
    CHECK(!parseTimestamp("2020-01-15", t));
    CHECK(!parseTimestamp("2020-01-15 10:30:00x", t));
    CHECK(!parseTimestamp("", t));

    // --- loadReviews on the small test file ---
    LoadResult r = loadReviews("tests/data/small_test.csv");
    CHECK(r.opened);
    CHECK(r.rowsRead == 12);
    CHECK(r.rowsSkipped == 7);
    CHECK(r.reviews.size() == 5);

    if (r.reviews.size() == 5) {
        CHECK(r.reviews[0].reviewId == "R001");
        CHECK(r.reviews[0].userId == "U1");
        CHECK(r.reviews[0].businessId == "B1");
        CHECK(r.reviews[0].stars == 5.0);
        CHECK(r.reviews[0].date == "2020-01-15 10:30:00");
        CHECK(r.reviews[0].timestamp == 1579084200);
        CHECK(r.reviews[3].stars == 3.5);
        CHECK(r.reviews[4].reviewId == "R005");
    }

    // --- missing file ---
    LoadResult missing = loadReviews("tests/data/does_not_exist.csv");
    CHECK(!missing.opened);
    CHECK(missing.reviews.empty());

    if (failures == 0) {
        std::cout << "All tests passed.\n";
        return 0;
    }

    std::cout << failures << " check(s) failed.\n";
    return 1;
}