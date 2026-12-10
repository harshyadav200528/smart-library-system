#pragma once
// Date utilities — YYYY-MM-DD arithmetic on the proleptic Gregorian calendar
// (Howard Hinnant's days_from_civil / civil_from_days algorithm).
// Used for loan due dates and fine calculation. No external dependencies.

#include <cstdio>
#include <ctime>
#include <string>

namespace dateutil {

// Days since 1970-01-01 for a civil date. O(1)
inline long daysFromCivil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    const long era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);       // [0, 399]
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<long>(doe) - 719468;
}

inline void civilFromDays(long z, int& y, unsigned& m, unsigned& d) {
    z += 719468;
    const long era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(z - era * 146097);    // [0, 146096]
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    y = static_cast<int>(yoe) + era * 400;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;                          // [0, 11]
    d = doy - (153 * mp + 2) / 5 + 1;                                 // [1, 31]
    m = mp + (mp < 10 ? 3 : -9);                                      // [1, 12]
    y += (m <= 2);
}

inline bool parseDate(const std::string& s, int& y, unsigned& m, unsigned& d) {
    if (s.size() != 10 || s[4] != '-' || s[7] != '-') return false;
    try {
        y = std::stoi(s.substr(0, 4));
        m = static_cast<unsigned>(std::stoi(s.substr(5, 2)));
        d = static_cast<unsigned>(std::stoi(s.substr(8, 2)));
    } catch (...) {
        return false;
    }
    return m >= 1 && m <= 12 && d >= 1 && d <= 31;
}

inline long toDays(const std::string& date) {
    int y;
    unsigned m, d;
    if (!parseDate(date, y, m, d)) return 0;
    return daysFromCivil(y, m, d);
}

inline std::string fromDays(long z) {
    int y;
    unsigned m, d;
    civilFromDays(z, y, m, d);
    char buf[16];
    std::snprintf(buf, sizeof buf, "%04d-%02u-%02u", y, m, d);
    return buf;
}

inline std::string today() {
    std::time_t t = std::time(nullptr);
    std::tm tmv{};
    localtime_r(&t, &tmv);
    char buf[16];
    std::snprintf(buf, sizeof buf, "%04d-%02d-%02d", tmv.tm_year + 1900,
                  tmv.tm_mon + 1, tmv.tm_mday);
    return buf;
}

inline std::string addDays(const std::string& date, long n) {
    return fromDays(toDays(date) + n);
}

// daysBetween(a, b) = b - a in days (negative when b is before a). O(1)
inline long daysBetween(const std::string& a, const std::string& b) {
    return toDays(b) - toDays(a);
}

}  // namespace dateutil
