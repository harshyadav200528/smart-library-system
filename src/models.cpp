// Model serialization: JSON (for the API) and CSV (for persistence).
// Shared helpers live in this translation unit only.

#include <sstream>
#include <vector>

#include "models/book.h"
#include "models/fine.h"
#include "models/loan.h"
#include "models/member.h"
#include "models/reservation.h"

namespace {

// Escape a string for JSON output.
std::string jsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 2);
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof buf, "\\u%04x", c);
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
        }
    }
    return out;
}

std::string jsonStr(const std::string& s) { return "\"" + jsonEscape(s) + "\""; }

// Split one CSV line, honouring double-quoted fields and "" escapes.
std::vector<std::string> splitCsv(const std::string& line) {
    std::vector<std::string> fields;
    std::string cur;
    bool inQuotes = false;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (inQuotes) {
            if (c == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    cur.push_back('"');
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                cur.push_back(c);
            }
        } else if (c == '"') {
            inQuotes = true;
        } else if (c == ',') {
            fields.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    fields.push_back(cur);
    return fields;
}

// Quote a CSV field when it contains a comma, quote or newline.
std::string csvField(const std::string& s) {
    if (s.find_first_of(",\"\n") == std::string::npos) return s;
    std::string out = "\"";
    for (char c : s) {
        if (c == '"') out += "\"\"";
        else out.push_back(c);
    }
    return out + "\"";
}

int toInt(const std::string& s, int fallback = 0) {
    try {
        return std::stoi(s);
    } catch (...) {
        return fallback;
    }
}

double toDouble(const std::string& s, double fallback = 0.0) {
    try {
        return std::stod(s);
    } catch (...) {
        return fallback;
    }
}

}  // namespace

// ---- Book ----
std::string Book::toJson() const {
    std::ostringstream o;
    o << "{\"isbn\":" << jsonStr(isbn) << ",\"title\":" << jsonStr(title)
      << ",\"author\":" << jsonStr(author) << ",\"year\":" << year
      << ",\"genre\":" << jsonStr(genre) << ",\"copies_total\":" << copiesTotal
      << ",\"copies_available\":" << copiesAvailable << "}";
    return o.str();
}

std::string Book::toCsv() const {
    std::ostringstream o;
    o << csvField(isbn) << "," << csvField(title) << "," << csvField(author)
      << "," << year << "," << csvField(genre) << "," << copiesTotal << ","
      << copiesAvailable;
    return o.str();
}

bool Book::fromCsv(const std::string& line, Book& out) {
    auto f = splitCsv(line);
    if (f.size() != 7) return false;
    out.isbn = f[0];
    out.title = f[1];
    out.author = f[2];
    out.year = toInt(f[3]);
    out.genre = f[4];
    out.copiesTotal = toInt(f[5], 1);
    out.copiesAvailable = toInt(f[6], out.copiesTotal);
    return !out.isbn.empty();
}

// ---- Member ----
std::string Member::toJson() const {
    std::ostringstream o;
    o << "{\"id\":" << jsonStr(id) << ",\"name\":" << jsonStr(name)
      << ",\"email\":" << jsonStr(email) << ",\"role\":" << jsonStr(role)
      << ",\"joined_date\":" << jsonStr(joinedDate)
      << ",\"max_loans\":" << maxLoans << "}";
    return o.str();
}

std::string Member::toCsv() const {
    std::ostringstream o;
    o << csvField(id) << "," << csvField(name) << "," << csvField(email)
      << "," << csvField(role) << "," << csvField(joinedDate) << "," << maxLoans;
    return o.str();
}

bool Member::fromCsv(const std::string& line, Member& out) {
    auto f = splitCsv(line);
    if (f.size() != 6) return false;
    out.id = f[0];
    out.name = f[1];
    out.email = f[2];
    out.role = f[3];
    out.joinedDate = f[4];
    out.maxLoans = toInt(f[5], 5);
    return !out.id.empty();
}

// ---- Loan ----
std::string Loan::toJson() const {
    std::ostringstream o;
    o << "{\"id\":" << jsonStr(id) << ",\"isbn\":" << jsonStr(isbn)
      << ",\"member_id\":" << jsonStr(memberId)
      << ",\"issue_date\":" << jsonStr(issueDate)
      << ",\"due_date\":" << jsonStr(dueDate)
      << ",\"return_date\":" << jsonStr(returnDate)
      << ",\"fine_amount\":" << fineAmount
      << ",\"status\":" << jsonStr(status) << "}";
    return o.str();
}

std::string Loan::toCsv() const {
    std::ostringstream o;
    o << csvField(id) << "," << csvField(isbn) << "," << csvField(memberId)
      << "," << csvField(issueDate) << "," << csvField(dueDate) << ","
      << csvField(returnDate) << "," << fineAmount << "," << csvField(status);
    return o.str();
}

bool Loan::fromCsv(const std::string& line, Loan& out) {
    auto f = splitCsv(line);
    if (f.size() != 8) return false;
    out.id = f[0];
    out.isbn = f[1];
    out.memberId = f[2];
    out.issueDate = f[3];
    out.dueDate = f[4];
    out.returnDate = f[5];
    out.fineAmount = toDouble(f[6]);
    out.status = f[7];
    return !out.id.empty();
}

// ---- Fine ----
std::string Fine::toJson() const {
    std::ostringstream o;
    o << "{\"id\":" << jsonStr(id) << ",\"loan_id\":" << jsonStr(loanId)
      << ",\"member_id\":" << jsonStr(memberId) << ",\"amount\":" << amount
      << ",\"paid\":" << (paid ? "true" : "false")
      << ",\"issued_date\":" << jsonStr(issuedDate)
      << ",\"due_date\":" << jsonStr(dueDate) << "}";
    return o.str();
}

std::string Fine::toCsv() const {
    std::ostringstream o;
    o << csvField(id) << "," << csvField(loanId) << "," << csvField(memberId)
      << "," << amount << "," << (paid ? "1" : "0") << ","
      << csvField(issuedDate) << "," << csvField(dueDate);
    return o.str();
}

bool Fine::fromCsv(const std::string& line, Fine& out) {
    auto f = splitCsv(line);
    if (f.size() != 7) return false;
    out.id = f[0];
    out.loanId = f[1];
    out.memberId = f[2];
    out.amount = toDouble(f[3]);
    out.paid = (f[4] == "1" || f[4] == "true");
    out.issuedDate = f[5];
    out.dueDate = f[6];
    return !out.id.empty();
}

// ---- Reservation ----
std::string Reservation::toJson() const {
    std::ostringstream o;
    o << "{\"id\":" << jsonStr(id) << ",\"isbn\":" << jsonStr(isbn)
      << ",\"member_id\":" << jsonStr(memberId)
      << ",\"reserved_date\":" << jsonStr(reservedDate)
      << ",\"status\":" << jsonStr(status) << "}";
    return o.str();
}

std::string Reservation::toCsv() const {
    std::ostringstream o;
    o << csvField(id) << "," << csvField(isbn) << "," << csvField(memberId)
      << "," << csvField(reservedDate) << "," << csvField(status);
    return o.str();
}

bool Reservation::fromCsv(const std::string& line, Reservation& out) {
    auto f = splitCsv(line);
    if (f.size() != 5) return false;
    out.id = f[0];
    out.isbn = f[1];
    out.memberId = f[2];
    out.reservedDate = f[3];
    out.status = f[4];
    return !out.id.empty();
}
