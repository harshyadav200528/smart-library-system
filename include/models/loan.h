#pragma once
// Model: Loan — one issue of a book to a member.
// dueDate = issueDate + 14 days. A loan is overdue when it is still active
// and today is past dueDate; the fine is computed by FineCalculator.

#include <string>

struct Loan {
    std::string id;          // e.g. "L0001"
    std::string isbn;
    std::string memberId;
    std::string issueDate;   // YYYY-MM-DD
    std::string dueDate;     // YYYY-MM-DD
    std::string returnDate;  // empty while active
    double fineAmount = 0.0;
    std::string status = "active";  // active | returned | overdue

    bool isActive() const { return returnDate.empty(); }

    std::string toJson() const;
    std::string toCsv() const;  // header: id,isbn,member_id,issue_date,due_date,return_date,fine_amount,status
    static bool fromCsv(const std::string& line, Loan& out);
};
