#pragma once
// FineCalculator — overdue fine policy.
//   fine = daysOverdue * kFinePerDay, capped at kMaxFine.
//   grace period: no fine for the first kGraceDays overdue.
// All pure functions, O(1).

#include <algorithm>
#include <string>

#include "backend/date_utils.h"

class FineCalculator {
public:
    static constexpr double kFinePerDay = 2.0;   // currency units per day
    static constexpr double kMaxFine = 100.0;    // hard cap per loan
    static constexpr int kGraceDays = 0;         // no grace period
    static constexpr int kLoanPeriodDays = 14;   // standard loan length

    // Days a loan is overdue as of `asOf` (0 when not overdue). O(1)
    static long daysOverdue(const std::string& dueDate, const std::string& asOf) {
        long d = dateutil::daysBetween(dueDate, asOf) - kGraceDays;
        return std::max(0L, d);
    }

    // Fine for a loan due on `dueDate`, evaluated at `asOf`. O(1)
    static double calculate(const std::string& dueDate, const std::string& asOf) {
        return std::min(kMaxFine, daysOverdue(dueDate, asOf) * kFinePerDay);
    }

    static std::string dueDateFor(const std::string& issueDate) {
        return dateutil::addDays(issueDate, kLoanPeriodDays);
    }
};
