#include "backend/library_service.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <ctime>

namespace {

std::string lower(const std::string& s) {
    std::string out = s;
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

std::string nowTimestamp() {
    std::time_t t = std::time(nullptr);
    std::tm tmv{};
    localtime_r(&t, &tmv);
    char buf[32];
    std::snprintf(buf, sizeof buf, "%04d-%02d-%02d %02d:%02d:%02d",
                  tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour,
                  tmv.tm_min, tmv.tm_sec);
    return buf;
}

std::string jsonEscapeLocal(const std::string& s) {
    std::string out;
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

}  // namespace

std::string Transaction::toJson() const {
    std::string o = "{\"id\":\"" + jsonEscapeLocal(id) + "\",\"timestamp\":\"" +
                    jsonEscapeLocal(timestamp) + "\",\"type\":\"" +
                    jsonEscapeLocal(type) + "\",\"detail\":\"" +
                    jsonEscapeLocal(detail) + "\",\"actor_id\":\"" +
                    jsonEscapeLocal(actorId) + "\"}";
    return o;
}

LibraryService::LibraryService(std::string dataDir) : store_(std::move(dataDir)) {}

int LibraryService::numericSuffix(const std::string& id) {
    size_t i = id.size();
    while (i > 0 && std::isdigit(static_cast<unsigned char>(id[i - 1]))) --i;
    if (i == id.size()) return 0;
    try {
        return std::stoi(id.substr(i));
    } catch (...) {
        return 0;
    }
}

std::string LibraryService::nextId(const std::string& prefix, int& counter) {
    ++counter;
    char buf[16];
    std::snprintf(buf, sizeof buf, "%04d", counter);
    return prefix + buf;
}

void LibraryService::log(const std::string& type, const std::string& detail,
                         const std::string& actorId) {
    Transaction t;
    t.id = nextId("T", txnCounter_);
    t.timestamp = nowTimestamp();
    t.type = type;
    t.detail = detail;
    t.actorId = actorId;
    txnLog_.push_back(t);
}

bool LibraryService::load() {
    store_.loadBooks(books_);
    store_.loadMembers(members_);
    store_.loadLoans(loans_);
    store_.loadFines(fines_);
    store_.loadReservations(reservations_);
    for (const auto& l : loans_) loanCounter_ = std::max(loanCounter_, numericSuffix(l.id));
    for (const auto& f : fines_) fineCounter_ = std::max(fineCounter_, numericSuffix(f.id));
    for (const auto& r : reservations_)
        reservationCounter_ = std::max(reservationCounter_, numericSuffix(r.id));
    rebuildIndexes();
    rebuildWaitlists();
    log("system", "Library loaded: " + std::to_string(books_.size()) +
                      " books, " + std::to_string(members_.size()) + " members, " +
                      std::to_string(loans_.size()) + " loans",
        "");
    return true;
}

void LibraryService::rebuildIndexes() {
    isbnIndex_.clear();
    memberIndex_.clear();
    titleIndex_.clear();
    trie_.clear();
    for (int i = 0; i < (int)books_.size(); ++i) {
        const Book& b = books_[i];
        isbnIndex_.insert(b.isbn, i);
        titleIndex_.insert(lower(b.title), b.isbn);
        trie_.insert(b.title, b.isbn);
        trie_.insert(b.author, b.isbn);
    }
    for (int i = 0; i < (int)members_.size(); ++i)
        memberIndex_.insert(members_[i].id, i);
    rebuildGraph();
}

void LibraryService::rebuildGraph() {
    graph_.clear();
    for (int i = 0; i < (int)books_.size(); ++i) graph_.addNode(i);
    // Related = same author (weight 3) or same genre (weight 2). O(n^2) at
    // seed scale; the graph itself is queried in O(V + E) by BFS.
    for (int i = 0; i < (int)books_.size(); ++i) {
        for (int j = i + 1; j < (int)books_.size(); ++j) {
            if (books_[i].author == books_[j].author)
                graph_.addEdge(i, j, 3.0);
            else if (books_[i].genre == books_[j].genre)
                graph_.addEdge(i, j, 2.0);
        }
    }
}

void LibraryService::rebuildWaitlists() {
    waitlists_.clear();
    for (const auto& r : reservations_) {
        if (r.status == "waiting") waitlists_[r.isbn].push(r);
    }
}

int LibraryService::bookIndex(const std::string& isbn) const {
    int idx = -1;
    return isbnIndex_.find(isbn, idx) ? idx : -1;
}

int LibraryService::memberIndex(const std::string& id) const {
    int idx = -1;
    return memberIndex_.find(id, idx) ? idx : -1;
}

int LibraryService::loanIndex(const std::string& id) const {
    for (int i = 0; i < (int)loans_.size(); ++i)
        if (loans_[i].id == id) return i;
    return -1;
}

int LibraryService::fineIndex(const std::string& id) const {
    for (int i = 0; i < (int)fines_.size(); ++i)
        if (fines_[i].id == id) return i;
    return -1;
}

int LibraryService::reservationIndex(const std::string& id) const {
    for (int i = 0; i < (int)reservations_.size(); ++i)
        if (reservations_[i].id == id) return i;
    return -1;
}

// ---------------- Books ----------------

bool LibraryService::getBook(const std::string& isbn, Book& out) const {
    int i = bookIndex(isbn);
    if (i < 0) return false;
    out = books_[i];
    return true;
}

bool LibraryService::addBook(const Book& book, std::string& err) {
    if (book.isbn.empty() || book.title.empty()) {
        err = "isbn and title are required";
        return false;
    }
    if (bookIndex(book.isbn) >= 0) {
        err = "book with this ISBN already exists";
        return false;
    }
    Book b = book;
    if (b.copiesTotal < 1) b.copiesTotal = 1;
    if (b.copiesAvailable < 0 || b.copiesAvailable > b.copiesTotal)
        b.copiesAvailable = b.copiesTotal;
    books_.push_back(b);
    rebuildIndexes();
    persistBooks();
    history_.push(Operation{"add_book", b.isbn, "", "", "", "", "", Book{}, 0.0});
    log("add_book", "Added book " + b.isbn + " \"" + b.title + "\"", "");
    return true;
}

bool LibraryService::updateBook(const std::string& isbn, const Book& book,
                                std::string& err) {
    int i = bookIndex(isbn);
    if (i < 0) {
        err = "book not found";
        return false;
    }
    Book b = book;
    b.isbn = isbn;  // ISBN is the identity, never changes
    int borrowed = books_[i].copiesTotal - books_[i].copiesAvailable;
    if (b.copiesTotal < borrowed) {
        err = "copies_total cannot be below copies currently on loan";
        return false;
    }
    b.copiesAvailable = b.copiesTotal - borrowed;
    books_[i] = b;
    rebuildIndexes();
    persistBooks();
    log("update_book", "Updated book " + isbn, "");
    return true;
}

bool LibraryService::removeBook(const std::string& isbn, std::string& err) {
    int i = bookIndex(isbn);
    if (i < 0) {
        err = "book not found";
        return false;
    }
    for (const auto& l : loans_) {
        if (l.isbn == isbn && l.isActive()) {
            err = "book has active loans and cannot be removed";
            return false;
        }
    }
    Book snapshot = books_[i];
    books_.erase(books_.begin() + i);
    rebuildIndexes();
    persistBooks();
    history_.push(Operation{"remove_book", isbn, "", "", "", "", "", snapshot, 0.0});
    log("remove_book", "Removed book " + isbn + " \"" + snapshot.title + "\"", "");
    return true;
}

std::vector<Book> LibraryService::searchTitle(const std::string& query) const {
    std::vector<Book> out;
    std::string q = lower(query);
    for (const auto& kv : titleIndex_.findContaining(q)) {
        Book b;
        if (getBook(kv.second, b)) out.push_back(b);
    }
    return out;
}

std::vector<Book> LibraryService::prefixSearch(const std::string& prefix) const {
    std::vector<Book> out;
    std::vector<std::string> seen;
    for (const auto& isbn : trie_.searchPrefix(prefix)) {
        if (std::find(seen.begin(), seen.end(), isbn) != seen.end()) continue;
        seen.push_back(isbn);
        Book b;
        if (getBook(isbn, b)) out.push_back(b);
    }
    return out;
}

std::vector<Book> LibraryService::relatedBooks(const std::string& isbn, int limit) const {
    std::vector<Book> out;
    int idx = bookIndex(isbn);
    if (idx < 0) return out;
    for (int rel : graph_.bfs(idx, 2)) {
        if ((int)out.size() >= limit) break;
        if (rel >= 0 && rel < (int)books_.size()) out.push_back(books_[rel]);
    }
    return out;
}

// ---------------- Members ----------------

bool LibraryService::getMember(const std::string& id, Member& out) const {
    int i = memberIndex(id);
    if (i < 0) return false;
    out = members_[i];
    return true;
}

bool LibraryService::addMember(const Member& member, std::string& err) {
    if (member.id.empty() || member.name.empty()) {
        err = "id and name are required";
        return false;
    }
    if (memberIndex(member.id) >= 0) {
        err = "member with this id already exists";
        return false;
    }
    if (member.role != "admin" && member.role != "librarian" &&
        member.role != "member") {
        err = "role must be admin, librarian or member";
        return false;
    }
    Member m = member;
    if (m.joinedDate.empty()) m.joinedDate = dateutil::today();
    if (m.maxLoans < 1) m.maxLoans = 5;
    members_.push_back(m);
    rebuildIndexes();
    persistMembers();
    log("add_member", "Added member " + m.id + " (" + m.name + ")", "");
    return true;
}

bool LibraryService::updateMember(const std::string& id, const Member& member,
                                  std::string& err) {
    int i = memberIndex(id);
    if (i < 0) {
        err = "member not found";
        return false;
    }
    if (member.role != "admin" && member.role != "librarian" &&
        member.role != "member") {
        err = "role must be admin, librarian or member";
        return false;
    }
    Member m = member;
    m.id = id;
    members_[i] = m;
    rebuildIndexes();
    persistMembers();
    log("update_member", "Updated member " + id, "");
    return true;
}

bool LibraryService::removeMember(const std::string& id, std::string& err) {
    int i = memberIndex(id);
    if (i < 0) {
        err = "member not found";
        return false;
    }
    if (activeLoanCount(id) > 0) {
        err = "member has active loans and cannot be removed";
        return false;
    }
    members_.erase(members_.begin() + i);
    rebuildIndexes();
    persistMembers();
    log("remove_member", "Removed member " + id, "");
    return true;
}

int LibraryService::activeLoanCount(const std::string& memberId) const {
    int n = 0;
    for (const auto& l : loans_)
        if (l.memberId == memberId && l.isActive()) ++n;
    return n;
}

// ---------------- Loans ----------------

bool LibraryService::issueBook(const std::string& isbn, const std::string& memberId,
                               Loan& out, std::string& err) {
    int bi = bookIndex(isbn);
    if (bi < 0) {
        err = "book not found";
        return false;
    }
    Member member;
    if (!getMember(memberId, member)) {
        err = "member not found";
        return false;
    }
    if (books_[bi].copiesAvailable <= 0) {
        err = "no copies available — reserve the book to join the waitlist";
        return false;
    }
    if (activeLoanCount(memberId) >= member.maxLoans) {
        err = "member has reached the loan limit (" +
              std::to_string(member.maxLoans) + ")";
        return false;
    }
    for (const auto& l : loans_) {
        if (l.isbn == isbn && l.memberId == memberId && l.isActive()) {
            err = "member already has this book on loan";
            return false;
        }
    }
    Loan loan;
    loan.id = nextId("L", loanCounter_);
    loan.isbn = isbn;
    loan.memberId = memberId;
    loan.issueDate = dateutil::today();
    loan.dueDate = FineCalculator::dueDateFor(loan.issueDate);
    loan.status = "active";
    loans_.push_back(loan);
    books_[bi].copiesAvailable--;
    persistBooks();
    persistLoans();
    history_.push(Operation{"issue", isbn, memberId, loan.id, "", "", "", Book{}, 0.0});
    log("issue", "Issued " + isbn + " to " + memberId + " (loan " + loan.id +
                     ", due " + loan.dueDate + ")",
        memberId);
    out = loan;
    return true;
}

bool LibraryService::returnBook(const std::string& loanId, double& fineCharged,
                                std::string& err) {
    int li = loanIndex(loanId);
    if (li < 0) {
        err = "loan not found";
        return false;
    }
    Loan& loan = loans_[li];
    if (!loan.isActive()) {
        err = "loan is already closed";
        return false;
    }
    std::string today = dateutil::today();
    fineCharged = FineCalculator::calculate(loan.dueDate, today);
    loan.returnDate = today;
    loan.fineAmount = fineCharged;
    loan.status = "returned";
    std::string fineId;
    if (fineCharged > 0) {
        Fine f;
        f.id = nextId("F", fineCounter_);
        f.loanId = loan.id;
        f.memberId = loan.memberId;
        f.amount = fineCharged;
        f.paid = false;
        f.issuedDate = today;
        f.dueDate = loan.dueDate;
        fines_.push_back(f);
        fineId = f.id;
        persistFines();
    }
    int bi = bookIndex(loan.isbn);
    if (bi >= 0) books_[bi].copiesAvailable++;
    persistBooks();
    persistLoans();
    history_.push(Operation{"return", loan.isbn, loan.memberId, loan.id, fineId,
                            "", "", Book{}, fineCharged});
    log("return", "Returned loan " + loan.id + " (" + loan.isbn + ")" +
                      (fineCharged > 0
                           ? " with fine " + std::to_string(fineCharged)
                           : " on time"),
        loan.memberId);
    return true;
}

bool LibraryService::renewLoan(const std::string& loanId, std::string& err) {
    int li = loanIndex(loanId);
    if (li < 0) {
        err = "loan not found";
        return false;
    }
    Loan& loan = loans_[li];
    if (!loan.isActive()) {
        err = "loan is already closed";
        return false;
    }
    if (FineCalculator::daysOverdue(loan.dueDate, dateutil::today()) > 0) {
        err = "overdue loans cannot be renewed — return the book first";
        return false;
    }
    std::string prevDue = loan.dueDate;
    // Renewal extends the loan by another full period from the current due
    // date, so renewing early still buys the member extra time.
    loan.dueDate = dateutil::addDays(loan.dueDate, FineCalculator::kLoanPeriodDays);
    persistLoans();
    history_.push(Operation{"renew", loan.isbn, loan.memberId, loan.id, "", "",
                            prevDue, Book{}, 0.0});
    log("renew", "Renewed loan " + loan.id + " to due " + loan.dueDate,
        loan.memberId);
    return true;
}

bool LibraryService::getLoan(const std::string& id, Loan& out) const {
    int i = loanIndex(id);
    if (i < 0) return false;
    out = loans_[i];
    return true;
}

std::vector<Loan> LibraryService::memberLoans(const std::string& memberId) const {
    std::vector<Loan> out;
    for (const auto& l : loans_)
        if (l.memberId == memberId) out.push_back(l);
    return out;
}

std::vector<Loan> LibraryService::overdueLoans() const {
    std::vector<Loan> out;
    std::string today = dateutil::today();
    for (const auto& l : loans_) {
        if (l.isActive() && FineCalculator::daysOverdue(l.dueDate, today) > 0) {
            Loan copy = l;
            copy.status = "overdue";
            out.push_back(copy);
        }
    }
    return out;
}

// ---------------- Fines ----------------

std::vector<Fine> LibraryService::memberFines(const std::string& memberId) const {
    std::vector<Fine> out;
    for (const auto& f : fines_)
        if (f.memberId == memberId) out.push_back(f);
    return out;
}

bool LibraryService::getFine(const std::string& id, Fine& out) const {
    int i = fineIndex(id);
    if (i < 0) return false;
    out = fines_[i];
    return true;
}

bool LibraryService::payFine(const std::string& fineId, std::string& err) {
    int i = fineIndex(fineId);
    if (i < 0) {
        err = "fine not found";
        return false;
    }
    if (fines_[i].paid) {
        err = "fine is already paid";
        return false;
    }
    fines_[i].paid = true;
    persistFines();
    history_.push(Operation{"pay_fine", "", fines_[i].memberId, fines_[i].loanId,
                            fineId, "", "", Book{}, fines_[i].amount});
    log("pay_fine", "Paid fine " + fineId + " (" +
                         std::to_string(fines_[i].amount) + ")",
        fines_[i].memberId);
    return true;
}

std::vector<Fine> LibraryService::topOverdueFines(int limit) const {
    MinHeap<FineEntry> heap;
    for (const auto& f : fines_)
        if (!f.paid) heap.push(FineEntry{f.dueDate, f.id});
    std::vector<Fine> out;
    while (!heap.empty() && (int)out.size() < limit) {
        FineEntry e = heap.pop();
        Fine f;
        if (getFine(e.fineId, f)) out.push_back(f);
    }
    return out;
}

// ---------------- Reservations / waitlist queue ----------------

bool LibraryService::reserveBook(const std::string& isbn, const std::string& memberId,
                                 Reservation& out, std::string& err) {
    if (bookIndex(isbn) < 0) {
        err = "book not found";
        return false;
    }
    Member member;
    if (!getMember(memberId, member)) {
        err = "member not found";
        return false;
    }
    auto& queue = waitlists_[isbn];
    for (const auto& r : queue.items()) {
        if (r.memberId == memberId && r.status == "waiting") {
            err = "member is already waiting for this book";
            return false;
        }
    }
    Reservation r;
    r.id = nextId("R", reservationCounter_);
    r.isbn = isbn;
    r.memberId = memberId;
    r.reservedDate = dateutil::today();
    r.status = "waiting";
    reservations_.push_back(r);
    queue.push(r);
    persistReservations();
    history_.push(Operation{"reserve", isbn, memberId, "", "", r.id, "", Book{}, 0.0});
    log("reserve", "Member " + memberId + " reserved " + isbn + " (position " +
                       std::to_string(queue.size()) + ")",
        memberId);
    out = r;
    return true;
}

std::vector<Reservation> LibraryService::queueFor(const std::string& isbn) const {
    auto it = waitlists_.find(isbn);
    if (it == waitlists_.end()) return {};
    return it->second.items();
}

int LibraryService::queuePosition(const std::string& isbn,
                                  const std::string& memberId) const {
    auto it = waitlists_.find(isbn);
    if (it == waitlists_.end()) return 0;
    size_t pos = 1;
    for (const auto& r : it->second.items()) {
        if (r.memberId == memberId) return static_cast<int>(pos);
        ++pos;
    }
    return 0;
}

bool LibraryService::cancelReservation(const std::string& reservationId,
                                       std::string& err) {
    int i = reservationIndex(reservationId);
    if (i < 0) {
        err = "reservation not found";
        return false;
    }
    if (reservations_[i].status != "waiting") {
        err = "reservation is already " + reservations_[i].status;
        return false;
    }
    reservations_[i].status = "cancelled";
    rebuildWaitlists();
    persistReservations();
    log("cancel_reservation", "Cancelled reservation " + reservationId, "");
    return true;
}

bool LibraryService::serveNext(const std::string& isbn, Loan& out, std::string& err) {
    auto it = waitlists_.find(isbn);
    if (it == waitlists_.end() || it->second.empty()) {
        err = "no one is waiting for this book";
        return false;
    }
    Reservation next = it->second.front();
    if (!issueBook(isbn, next.memberId, out, err)) return false;
    int i = reservationIndex(next.id);
    if (i >= 0) reservations_[i].status = "fulfilled";
    rebuildWaitlists();
    persistReservations();
    log("serve_next", "Served reservation " + next.id + " for " + isbn, next.memberId);
    return true;
}

// ---------------- Undo & audit ----------------

bool LibraryService::undo(std::string& err) {
    if (history_.empty()) {
        err = "nothing to undo";
        return false;
    }
    Operation op = history_.pop();
    if (op.kind == "add_book") {
        int i = bookIndex(op.isbn);
        if (i >= 0) {
            books_.erase(books_.begin() + i);
            rebuildIndexes();
            persistBooks();
        }
        log("undo", "Undid add_book " + op.isbn, "");
        return true;
    }
    if (op.kind == "remove_book") {
        books_.push_back(op.bookSnapshot);
        rebuildIndexes();
        persistBooks();
        log("undo", "Undid remove_book " + op.isbn, "");
        return true;
    }
    if (op.kind == "issue") {
        int li = loanIndex(op.loanId);
        if (li >= 0) {
            loans_.erase(loans_.begin() + li);
            int bi = bookIndex(op.isbn);
            if (bi >= 0) books_[bi].copiesAvailable++;
            persistBooks();
            persistLoans();
        }
        log("undo", "Undid issue of loan " + op.loanId, "");
        return true;
    }
    if (op.kind == "return") {
        int li = loanIndex(op.loanId);
        if (li < 0) {
            err = "original loan no longer exists";
            return false;
        }
        loans_[li].returnDate.clear();
        loans_[li].fineAmount = 0.0;
        loans_[li].status = "active";
        int bi = bookIndex(op.isbn);
        if (bi >= 0) books_[bi].copiesAvailable--;
        if (!op.fineId.empty()) {
            int fi = fineIndex(op.fineId);
            if (fi >= 0) {
                fines_.erase(fines_.begin() + fi);
                persistFines();
            }
        }
        persistBooks();
        persistLoans();
        log("undo", "Undid return of loan " + op.loanId, "");
        return true;
    }
    if (op.kind == "renew") {
        int li = loanIndex(op.loanId);
        if (li >= 0) {
            loans_[li].dueDate = op.prevDueDate;
            persistLoans();
        }
        log("undo", "Undid renew of loan " + op.loanId, "");
        return true;
    }
    if (op.kind == "reserve") {
        int i = reservationIndex(op.reservationId);
        if (i >= 0) {
            reservations_[i].status = "cancelled";
            rebuildWaitlists();
            persistReservations();
        }
        log("undo", "Undid reservation " + op.reservationId, "");
        return true;
    }
    if (op.kind == "pay_fine") {
        int fi = fineIndex(op.fineId);
        if (fi >= 0) {
            fines_[fi].paid = false;
            persistFines();
        }
        log("undo", "Undid payment of fine " + op.fineId, "");
        return true;
    }
    err = "unknown operation kind: " + op.kind;
    return false;
}

std::vector<Transaction> LibraryService::recentTransactions(size_t count) const {
    return txnLog_.last(count);
}

// ---------------- Stats ----------------

LibraryStats LibraryService::stats() const {
    LibraryStats s;
    s.totalBooks = static_cast<int>(books_.size());
    for (const auto& b : books_) {
        s.totalCopies += b.copiesTotal;
        s.copiesAvailable += b.copiesAvailable;
    }
    s.totalMembers = static_cast<int>(members_.size());
    std::string today = dateutil::today();
    for (const auto& l : loans_) {
        if (l.isActive()) {
            ++s.activeLoans;
            if (FineCalculator::daysOverdue(l.dueDate, today) > 0) ++s.overdueLoans;
        }
    }
    for (const auto& f : fines_) {
        if (!f.paid) {
            ++s.unpaidFines;
            s.unpaidFineAmount += f.amount;
        }
    }
    for (const auto& r : reservations_)
        if (r.status == "waiting") ++s.waitingReservations;
    s.totalTransactions = static_cast<int>(txnLog_.size());
    return s;
}
