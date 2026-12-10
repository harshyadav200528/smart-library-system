#pragma once
// Model: Fine — a monetary penalty raised against a member for an overdue
// loan. Fines are prioritised by the Min-Heap (earliest due date first).

#include <string>

struct Fine {
    std::string id;          // e.g. "F0001"
    std::string loanId;
    std::string memberId;
    double amount = 0.0;
    bool paid = false;
    std::string issuedDate;  // YYYY-MM-DD

    // For the Min-Heap: earlier due date == higher priority.
    // Compared by (dueDate, id) via the owning service's comparator.
    std::string dueDate;     // due date of the underlying loan

    std::string toJson() const;
    std::string toCsv() const;  // header: id,loan_id,member_id,amount,paid,issued_date,due_date
    static bool fromCsv(const std::string& line, Fine& out);
};
