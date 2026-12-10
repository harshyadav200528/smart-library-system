#include "backend/csv_store.h"

#include <fstream>
#include <sstream>

namespace {

std::string joinPath(const std::string& dir, const std::string& file) {
    if (dir.empty()) return file;
    if (dir.back() == '/') return dir + file;
    return dir + "/" + file;
}

}  // namespace

bool CsvStore::readLines(const std::string& file,
                         std::vector<std::string>& out) const {
    std::ifstream in(joinPath(dataDir_, file));
    if (!in) return false;  // missing file -> caller treats as empty
    std::string line;
    bool first = true;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (first) {  // skip header row
            first = false;
            continue;
        }
        if (!line.empty()) out.push_back(line);
    }
    return true;
}

bool CsvStore::writeLines(const std::string& file,
                          const std::vector<std::string>& lines) const {
    std::ofstream out(joinPath(dataDir_, file), std::ios::trunc);
    if (!out) return false;
    for (const auto& l : lines) out << l << '\n';
    return static_cast<bool>(out);
}

bool CsvStore::loadBooks(std::vector<Book>& out) const {
    std::vector<std::string> lines;
    readLines("books.csv", lines);
    for (const auto& l : lines) {
        Book b;
        if (Book::fromCsv(l, b)) out.push_back(b);
    }
    return true;
}

bool CsvStore::loadMembers(std::vector<Member>& out) const {
    std::vector<std::string> lines;
    readLines("members.csv", lines);
    for (const auto& l : lines) {
        Member m;
        if (Member::fromCsv(l, m)) out.push_back(m);
    }
    return true;
}

bool CsvStore::loadLoans(std::vector<Loan>& out) const {
    std::vector<std::string> lines;
    readLines("loans.csv", lines);
    for (const auto& l : lines) {
        Loan ln;
        if (Loan::fromCsv(l, ln)) out.push_back(ln);
    }
    return true;
}

bool CsvStore::loadFines(std::vector<Fine>& out) const {
    std::vector<std::string> lines;
    readLines("fines.csv", lines);
    for (const auto& l : lines) {
        Fine f;
        if (Fine::fromCsv(l, f)) out.push_back(f);
    }
    return true;
}

bool CsvStore::loadReservations(std::vector<Reservation>& out) const {
    std::vector<std::string> lines;
    readLines("reservations.csv", lines);
    for (const auto& l : lines) {
        Reservation r;
        if (Reservation::fromCsv(l, r)) out.push_back(r);
    }
    return true;
}

bool CsvStore::saveBooks(const std::vector<Book>& books) const {
    std::vector<std::string> lines{
        "isbn,title,author,year,genre,copies_total,copies_available"};
    for (const auto& b : books) lines.push_back(b.toCsv());
    return writeLines("books.csv", lines);
}

bool CsvStore::saveMembers(const std::vector<Member>& members) const {
    std::vector<std::string> lines{"id,name,email,role,joined_date,max_loans"};
    for (const auto& m : members) lines.push_back(m.toCsv());
    return writeLines("members.csv", lines);
}

bool CsvStore::saveLoans(const std::vector<Loan>& loans) const {
    std::vector<std::string> lines{
        "id,isbn,member_id,issue_date,due_date,return_date,fine_amount,status"};
    for (const auto& l : loans) lines.push_back(l.toCsv());
    return writeLines("loans.csv", lines);
}

bool CsvStore::saveFines(const std::vector<Fine>& fines) const {
    std::vector<std::string> lines{
        "id,loan_id,member_id,amount,paid,issued_date,due_date"};
    for (const auto& f : fines) lines.push_back(f.toCsv());
    return writeLines("fines.csv", lines);
}

bool CsvStore::saveReservations(const std::vector<Reservation>& reservations) const {
    std::vector<std::string> lines{"id,isbn,member_id,reserved_date,status"};
    for (const auto& r : reservations) lines.push_back(r.toCsv());
    return writeLines("reservations.csv", lines);
}
