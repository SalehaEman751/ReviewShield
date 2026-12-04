// csv_loader.cpp
// CSV loader for ReviewShield. See CsvLoader.h.
//
// Limitation: fields are split on commas; quoted fields are NOT supported.
// The project CSVs contain none. A row with a stray comma has the wrong
// column count and is skipped and counted, not misread.

#include "CsvLoader.h"

#include <cstdio>
#include <fstream>

namespace {

bool isLeapYear(int y) {
    return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
}

int daysInMonth(int y, int m) {
    static const int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return (m == 2 && isLeapYear(y)) ? 29 : days[m - 1];
}

// Days since 1970-01-01 for a civil date (Howard Hinnant's algorithm).
// Our own copy; tools/ring_generator.cpp is deliberately left untouched.
int64_t daysFromCivil(int y, int m, int d) {
    y -= (m <= 2);
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const int64_t yoe = y - era * 400;
    const int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

// Splits on commas, keeping empty fields (including a trailing one).
std::vector<std::string> splitCsvLine(const std::string &line) {
    std::vector<std::string> fields;
    std::string cur;
    for (char c : line) {
        if (c == ',') {
            fields.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    fields.push_back(cur);
    return fields;
}

std::string trim(const std::string &s) {
    const char *ws = " \t\r\n";
    const size_t b = s.find_first_not_of(ws);
    if (b == std::string::npos) return "";
    const size_t e = s.find_last_not_of(ws);
    return s.substr(b, e - b + 1);
}

bool parseStars(const std::string &text, double &out) {
    try {
        size_t pos = 0;
        const double v = std::stod(text, &pos);
        if (pos != text.size()) return false;  // trailing junk, e.g. "4abc"
        if (!(v >= 1.0 && v <= 5.0)) return false;  // also rejects NaN
        out = v;
        return true;
    } catch (...) {
        return false;  // not a number at all
    }
}

}  // namespace

bool parseTimestamp(const std::string &text, int64_t &out) {
    int Y, M, D, h, mi, s, used = 0;
    if (std::sscanf(text.c_str(), "%d-%d-%d %d:%d:%d%n", &Y, &M, &D, &h, &mi, &s, &used) != 6)
        return false;
    if (text[static_cast<size_t>(used)] != '\0') return false;  // trailing junk
    if (Y < 1900 || Y > 2100) return false;
    if (M < 1 || M > 12) return false;
    if (D < 1 || D > daysInMonth(Y, M)) return false;
    if (h < 0 || h > 23 || mi < 0 || mi > 59 || s < 0 || s > 59) return false;
    out = daysFromCivil(Y, M, D) * 86400 + h * 3600 + mi * 60 + s;
    return true;
}

LoadResult loadReviews(const std::string &path) {
    LoadResult result;
    std::ifstream in(path);
    if (!in) return result;  // opened stays false
    result.opened = true;

    std::string line;
    std::getline(in, line);  // header row, ignored

    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();  // Windows CRLF
        if (trim(line).empty()) continue;                           // blank line
        ++result.rowsRead;

        const std::vector<std::string> f = splitCsvLine(line);
        if (f.size() != 5) { ++result.rowsSkipped; continue; }

        Review r;
        r.reviewId = trim(f[0]);
        r.userId = trim(f[1]);
        r.businessId = trim(f[2]);
        r.date = trim(f[4]);

        if (r.reviewId.empty() || r.userId.empty() || r.businessId.empty() ||
            !parseStars(trim(f[3]), r.stars) || !parseTimestamp(r.date, r.timestamp)) {
            ++result.rowsSkipped;
            continue;
        }
        result.reviews.push_back(std::move(r));
    }
    return result;
}