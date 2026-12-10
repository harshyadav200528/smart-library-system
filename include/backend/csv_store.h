#pragma once
// CsvStore — real-time CSV persistence layer.
// Every mutation in LibraryService ends with a save*() call, so the CSV
// files on disk always reflect the in-memory state. Files are loaded at
// startup; missing files are treated as empty collections (seed data ships
// in data/*.csv).

#include <string>
#include <vector>

#include "models/book.h"
#include "models/fine.h"
#include "models/loan.h"
#include "models/member.h"
#include "models/reservation.h"

class CsvStore {
public:
    explicit CsvStore(std::string dataDir) : dataDir_(std::move(dataDir)) {}

    bool loadBooks(std::vector<Book>& out) const;
    bool loadMembers(std::vector<Member>& out) const;
    bool loadLoans(std::vector<Loan>& out) const;
    bool loadFines(std::vector<Fine>& out) const;
    bool loadReservations(std::vector<Reservation>& out) const;

    bool saveBooks(const std::vector<Book>& books) const;
    bool saveMembers(const std::vector<Member>& members) const;
    bool saveLoans(const std::vector<Loan>& loans) const;
    bool saveFines(const std::vector<Fine>& fines) const;
    bool saveReservations(const std::vector<Reservation>& reservations) const;

    const std::string& dataDir() const { return dataDir_; }

private:
    std::string dataDir_;

    bool readLines(const std::string& file, std::vector<std::string>& out) const;
    bool writeLines(const std::string& file,
                    const std::vector<std::string>& lines) const;
};
