#pragma once
// Model: Reservation — a member's place in a book's waitlist queue.
// Positions are FIFO: position 1 is served first when a copy is returned.

#include <string>

struct Reservation {
    std::string id;          // e.g. "R0001"
    std::string isbn;
    std::string memberId;
    std::string reservedDate;  // YYYY-MM-DD
    std::string status = "waiting";  // waiting | fulfilled | cancelled

    bool operator==(const Reservation& o) const { return id == o.id; }

    std::string toJson() const;
    std::string toCsv() const;  // header: id,isbn,member_id,reserved_date,status
    static bool fromCsv(const std::string& line, Reservation& out);
};
