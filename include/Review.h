// Review.h
// Shared struct for one review row loaded from a ReviewShield CSV.
// CSV columns: review_id, user_id, business_id, stars, review_date

#pragma once

#include <cstdint>
#include <string>

struct Review {
    std::string reviewId;
    std::string userId;       // synthetic reviewers start with "SYN_"
    std::string businessId;
    double stars = 0.0;       // 1.0 to 5.0
    std::string date;         // original text, "YYYY-MM-DD HH:MM:SS"
    int64_t timestamp = 0;    // same moment as seconds since 1970-01-01 00:00:00 UTC
};