#include "api/router.h"

#include <algorithm>
#include <cctype>

#include "api/json_util.h"

using namespace jsonutil;

namespace {

std::string errJson(const std::string& message) {
    return "{\"error\":" + str(message) + "}";
}

std::string okJson(const std::string& message) {
    return "{\"ok\":true,\"message\":" + str(message) + "}";
}

template <typename T>
std::string toJsonArray(const std::vector<T>& items) {
    std::string out = "[";
    for (size_t i = 0; i < items.size(); ++i) {
        if (i) out += ",";
        out += items[i].toJson();
    }
    return out + "]";
}

// Parse a Book from a JSON request body. Returns false + err on bad input.
bool parseBook(const std::string& body, Book& b, std::string& err) {
    if (!getString(body, "isbn", b.isbn) || b.isbn.empty()) {
        err = "isbn is required";
        return false;
    }
    if (!getString(body, "title", b.title) || b.title.empty()) {
        err = "title is required";
        return false;
    }
    getString(body, "author", b.author);
    int year = 0;
    if (getInt(body, "year", year)) b.year = year;
    getString(body, "genre", b.genre);
    int total = 1;
    if (getInt(body, "copies_total", total)) b.copiesTotal = total;
    int avail = -1;
    if (getInt(body, "copies_available", avail)) b.copiesAvailable = avail;
    else b.copiesAvailable = b.copiesTotal;
    return true;
}

bool parseMember(const std::string& body, Member& m, std::string& err) {
    if (!getString(body, "id", m.id) || m.id.empty()) {
        err = "id is required";
        return false;
    }
    if (!getString(body, "name", m.name) || m.name.empty()) {
        err = "name is required";
        return false;
    }
    getString(body, "email", m.email);
    if (!getString(body, "role", m.role)) m.role = "member";
    getString(body, "joined_date", m.joinedDate);
    int maxLoans = 5;
    if (getInt(body, "max_loans", maxLoans)) m.maxLoans = maxLoans;
    return true;
}

}  // namespace

Response Response::error(int status, const std::string& message) {
    return Response{status, errJson(message)};
}

int Router::roleLevel(const std::string& role) {
    if (role == "admin") return 3;
    if (role == "librarian") return 2;
    if (role == "member") return 1;
    return 0;
}

std::vector<std::string> Router::splitPath(const std::string& path) {
    std::vector<std::string> parts;
    size_t start = 0;
    while (start < path.size()) {
        size_t slash = path.find('/', start);
        std::string seg = path.substr(start, slash == std::string::npos
                                                 ? std::string::npos
                                                 : slash - start);
        if (!seg.empty()) parts.push_back(seg);
        if (slash == std::string::npos) break;
        start = slash + 1;
    }
    return parts;
}

std::string Router::urlDecode(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size()) {
            auto hex = [](char c) -> int {
                if (c >= '0' && c <= '9') return c - '0';
                if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                return -1;
            };
            int hi = hex(s[i + 1]), lo = hex(s[i + 2]);
            if (hi >= 0 && lo >= 0) {
                out.push_back(static_cast<char>(hi * 16 + lo));
                i += 2;
                continue;
            }
        }
        out.push_back(s[i] == '+' ? ' ' : s[i]);
    }
    return out;
}

bool Router::matchPattern(const std::string& pattern, const std::string& path,
                          std::map<std::string, std::string>& params) {
    auto pParts = splitPath(pattern);
    auto parts = splitPath(path);
    if (pParts.size() != parts.size()) return false;
    for (size_t i = 0; i < pParts.size(); ++i) {
        if (!pParts[i].empty() && pParts[i][0] == ':') {
            params[pParts[i].substr(1)] = urlDecode(parts[i]);
        } else if (pParts[i] != parts[i]) {
            return false;
        }
    }
    return true;
}

Response Router::dispatch(const Request& req) const {
    bool pathMatched = false;
    for (const auto& route : routes_) {
        std::map<std::string, std::string> params;
        if (!matchPattern(route.pattern, req.path, params)) continue;
        pathMatched = true;
        if (route.method != req.method) continue;
        // Role enforcement: X-Role header (demo token scheme).
        std::string role = req.header("x-role");
        if (role.empty()) role = "member";  // unauthenticated reads as member
        int level = roleLevel(role);
        if (route.minRole > 0 && level == 0)
            return Response::error(401, "unknown role — send X-Role: admin, librarian or member");
        if (level < route.minRole)
            return Response::error(403, "forbidden: this endpoint needs role level " +
                                            std::to_string(route.minRole));
        return route.handler(req, params);
    }
    if (pathMatched) return Response::error(405, "method not allowed for this path");
    return Response::error(404, "no such endpoint: " + req.method + " " + req.path);
}

void Router::registerRoutes() {
    // Static segments are registered before :param patterns so that e.g.
    // /api/loans/overdue wins over /api/loans/:id.
    add("GET", "/api/health", 0, [this](const Request& r, const auto&) { return health(r); });
    add("GET", "/api/stats", 1, [this](const Request& r, const auto&) { return stats(r); });
    add("GET", "/api/transactions", 2, [this](const Request& r, const auto&) { return transactions(r); });
    add("POST", "/api/undo", 2, [this](const Request& r, const auto&) { return undo(r); });
    add("POST", "/api/auth/login", 0, [this](const Request& r, const auto&) { return login(r); });
    add("GET", "/api/auth/me", 1, [this](const Request& r, const auto&) { return me(r); });

    // Books
    add("GET", "/api/books/search", 1, [this](const Request& r, const auto&) { return searchBooks(r); });
    add("GET", "/api/books/prefix", 1, [this](const Request& r, const auto&) { return prefixBooks(r); });
    add("GET", "/api/books/:isbn/related", 1, [this](const Request& r, const auto& p) { return relatedBooks(r, p.at("isbn")); });
    add("GET", "/api/books/:isbn", 1, [this](const Request& r, const auto& p) { return getBook(r, p.at("isbn")); });
    add("GET", "/api/books", 1, [this](const Request& r, const auto&) { return listBooks(r); });
    add("POST", "/api/books", 2, [this](const Request& r, const auto&) { return createBook(r); });
    add("PUT", "/api/books/:isbn", 2, [this](const Request& r, const auto& p) { return updateBook(r, p.at("isbn")); });
    add("DELETE", "/api/books/:isbn", 2, [this](const Request& r, const auto& p) { return deleteBook(r, p.at("isbn")); });

    // Members
    add("GET", "/api/members/:id", 1, [this](const Request& r, const auto& p) { return getMember(r, p.at("id")); });
    add("GET", "/api/members", 1, [this](const Request& r, const auto&) { return listMembers(r); });
    add("POST", "/api/members", 3, [this](const Request& r, const auto&) { return createMember(r); });
    add("PUT", "/api/members/:id", 3, [this](const Request& r, const auto& p) { return updateMember(r, p.at("id")); });
    add("DELETE", "/api/members/:id", 3, [this](const Request& r, const auto& p) { return deleteMember(r, p.at("id")); });

    // Loans
    add("GET", "/api/loans/overdue", 1, [this](const Request& r, const auto&) { return overdueLoans(r); });
    add("GET", "/api/loans/member/:memberId", 1, [this](const Request& r, const auto& p) { return memberLoans(r, p.at("memberId")); });
    add("GET", "/api/loans/:id", 1, [this](const Request& r, const auto& p) { return getLoan(r, p.at("id")); });
    add("GET", "/api/loans", 1, [this](const Request& r, const auto&) { return listLoans(r); });
    add("POST", "/api/loans/issue", 2, [this](const Request& r, const auto&) { return issueLoan(r); });
    add("POST", "/api/loans/return", 2, [this](const Request& r, const auto&) { return returnLoan(r); });
    add("POST", "/api/loans/renew", 2, [this](const Request& r, const auto&) { return renewLoan(r); });

    // Fines
    add("GET", "/api/fines/overdue", 1, [this](const Request& r, const auto&) { return overdueFines(r); });
    add("GET", "/api/fines/member/:memberId", 1, [this](const Request& r, const auto& p) { return memberFines(r, p.at("memberId")); });
    add("GET", "/api/fines", 1, [this](const Request& r, const auto&) { return listFines(r); });
    add("POST", "/api/fines/:id/pay", 1, [this](const Request& r, const auto& p) { return payFine(r, p.at("id")); });

    // Reservations
    add("POST", "/api/reservations/:isbn/next", 2, [this](const Request& r, const auto& p) { return serveNext(r, p.at("isbn")); });
    add("GET", "/api/reservations/:isbn", 1, [this](const Request& r, const auto& p) { return reservationQueue(r, p.at("isbn")); });
    add("POST", "/api/reservations", 1, [this](const Request& r, const auto&) { return createReservation(r); });
    add("DELETE", "/api/reservations/:id", 1, [this](const Request& r, const auto& p) { return cancelReservation(r, p.at("id")); });
}

// ---------------- Misc ----------------

Response Router::health(const Request&) const {
    return Response::ok(
        "{\"status\":\"ok\",\"service\":\"smart-library-system\",\"version\":\"1.0.0\"}");
}

Response Router::stats(const Request&) const {
    LibraryStats s = service_.stats();
    std::string o = "{\"total_books\":" + std::to_string(s.totalBooks) +
                    ",\"total_copies\":" + std::to_string(s.totalCopies) +
                    ",\"copies_available\":" + std::to_string(s.copiesAvailable) +
                    ",\"total_members\":" + std::to_string(s.totalMembers) +
                    ",\"active_loans\":" + std::to_string(s.activeLoans) +
                    ",\"overdue_loans\":" + std::to_string(s.overdueLoans) +
                    ",\"unpaid_fines\":" + std::to_string(s.unpaidFines) +
                    ",\"unpaid_fine_amount\":" + std::to_string(s.unpaidFineAmount) +
                    ",\"waiting_reservations\":" +
                    std::to_string(s.waitingReservations) +
                    ",\"total_transactions\":" + std::to_string(s.totalTransactions) + "}";
    return Response::ok(o);
}

Response Router::transactions(const Request& req) const {
    int limit = 50;
    std::string l = req.queryParam("limit");
    if (!l.empty()) {
        try {
            limit = std::stoi(l);
        } catch (...) {
        }
    }
    return Response::ok(toJsonArray(service_.recentTransactions(limit)));
}

Response Router::undo(const Request&) const {
    std::string err;
    if (!service_.undo(err)) return Response::error(400, err);
    return Response::ok(okJson("undid last operation"));
}

Response Router::login(const Request& req) const {
    std::string memberId;
    if (!getString(req.body, "member_id", memberId) || memberId.empty())
        return Response::error(400, "member_id is required");
    Member m;
    if (!service_.getMember(memberId, m))
        return Response::error(404, "member not found");
    std::string token = m.id + ":" + m.role;
    return Response::ok("{\"member_id\":" + str(m.id) + ",\"name\":" + str(m.name) +
                         ",\"role\":" + str(m.role) + ",\"token\":" + str(token) + "}");
}

Response Router::me(const Request& req) const {
    std::string userId = req.header("x-user-id");
    if (userId.empty()) return Response::error(401, "send X-User-Id header");
    Member m;
    if (!service_.getMember(userId, m)) return Response::error(404, "member not found");
    return Response::ok(m.toJson());
}

// ---------------- Books ----------------

Response Router::listBooks(const Request&) const {
    return Response::ok(toJsonArray(service_.listBooks()));
}

Response Router::getBook(const Request&, const std::string& isbn) const {
    Book b;
    if (!service_.getBook(isbn, b)) return Response::error(404, "book not found");
    return Response::ok(b.toJson());
}

Response Router::createBook(const Request& req) const {
    Book b;
    std::string err;
    if (!parseBook(req.body, b, err)) return Response::error(400, err);
    if (!service_.addBook(b, err)) return Response::error(400, err);
    Book saved;
    service_.getBook(b.isbn, saved);
    return Response::created(saved.toJson());
}

Response Router::updateBook(const Request& req, const std::string& isbn) const {
    Book existing;
    if (!service_.getBook(isbn, existing)) return Response::error(404, "book not found");
    Book b = existing;
    std::string s;
    int n;
    if (getString(req.body, "title", s)) b.title = s;
    if (getString(req.body, "author", s)) b.author = s;
    if (getInt(req.body, "year", n)) b.year = n;
    if (getString(req.body, "genre", s)) b.genre = s;
    if (getInt(req.body, "copies_total", n)) b.copiesTotal = n;
    std::string err;
    if (!service_.updateBook(isbn, b, err)) return Response::error(400, err);
    service_.getBook(isbn, b);
    return Response::ok(b.toJson());
}

Response Router::deleteBook(const Request&, const std::string& isbn) const {
    std::string err;
    if (!service_.removeBook(isbn, err)) return Response::error(400, err);
    return Response::ok(okJson("book deleted"));
}

Response Router::searchBooks(const Request& req) const {
    std::string q = req.queryParam("q");
    if (q.empty()) return Response::error(400, "query param q is required");
    return Response::ok(toJsonArray(service_.searchTitle(urlDecode(q))));
}

Response Router::prefixBooks(const Request& req) const {
    std::string p = req.queryParam("prefix");
    if (p.empty()) return Response::error(400, "query param prefix is required");
    return Response::ok(toJsonArray(service_.prefixSearch(urlDecode(p))));
}

Response Router::relatedBooks(const Request&, const std::string& isbn) const {
    Book b;
    if (!service_.getBook(isbn, b)) return Response::error(404, "book not found");
    return Response::ok(toJsonArray(service_.relatedBooks(isbn)));
}

// ---------------- Members ----------------

Response Router::listMembers(const Request&) const {
    return Response::ok(toJsonArray(service_.listMembers()));
}

Response Router::getMember(const Request&, const std::string& id) const {
    Member m;
    if (!service_.getMember(id, m)) return Response::error(404, "member not found");
    return Response::ok(m.toJson());
}

Response Router::createMember(const Request& req) const {
    Member m;
    std::string err;
    if (!parseMember(req.body, m, err)) return Response::error(400, err);
    if (!service_.addMember(m, err)) return Response::error(400, err);
    Member saved;
    service_.getMember(m.id, saved);
    return Response::created(saved.toJson());
}

Response Router::updateMember(const Request& req, const std::string& id) const {
    Member existing;
    if (!service_.getMember(id, existing)) return Response::error(404, "member not found");
    Member m = existing;
    std::string s;
    int n;
    if (getString(req.body, "name", s)) m.name = s;
    if (getString(req.body, "email", s)) m.email = s;
    if (getString(req.body, "role", s)) m.role = s;
    if (getInt(req.body, "max_loans", n)) m.maxLoans = n;
    std::string err;
    if (!service_.updateMember(id, m, err)) return Response::error(400, err);
    service_.getMember(id, m);
    return Response::ok(m.toJson());
}

Response Router::deleteMember(const Request&, const std::string& id) const {
    std::string err;
    if (!service_.removeMember(id, err)) return Response::error(400, err);
    return Response::ok(okJson("member deleted"));
}

// ---------------- Loans ----------------

Response Router::listLoans(const Request&) const {
    return Response::ok(toJsonArray(service_.listLoans()));
}

Response Router::getLoan(const Request&, const std::string& id) const {
    Loan l;
    if (!service_.getLoan(id, l)) return Response::error(404, "loan not found");
    return Response::ok(l.toJson());
}

Response Router::memberLoans(const Request&, const std::string& memberId) const {
    Member m;
    if (!service_.getMember(memberId, m)) return Response::error(404, "member not found");
    return Response::ok(toJsonArray(service_.memberLoans(memberId)));
}

Response Router::overdueLoans(const Request&) const {
    return Response::ok(toJsonArray(service_.overdueLoans()));
}

Response Router::issueLoan(const Request& req) const {
    std::string isbn, memberId;
    if (!getString(req.body, "isbn", isbn) || isbn.empty())
        return Response::error(400, "isbn is required");
    if (!getString(req.body, "member_id", memberId) || memberId.empty())
        return Response::error(400, "member_id is required");
    Loan loan;
    std::string err;
    if (!service_.issueBook(isbn, memberId, loan, err))
        return Response::error(400, err);
    return Response::created(loan.toJson());
}

Response Router::returnLoan(const Request& req) const {
    std::string loanId;
    if (!getString(req.body, "loan_id", loanId) || loanId.empty())
        return Response::error(400, "loan_id is required");
    double fine = 0.0;
    std::string err;
    if (!service_.returnBook(loanId, fine, err)) return Response::error(400, err);
    Loan loan;
    service_.getLoan(loanId, loan);
    return Response::ok("{\"loan\":" + loan.toJson() +
                         ",\"fine_charged\":" + std::to_string(fine) + "}");
}

Response Router::renewLoan(const Request& req) const {
    std::string loanId;
    if (!getString(req.body, "loan_id", loanId) || loanId.empty())
        return Response::error(400, "loan_id is required");
    std::string err;
    if (!service_.renewLoan(loanId, err)) return Response::error(400, err);
    Loan loan;
    service_.getLoan(loanId, loan);
    return Response::ok(loan.toJson());
}

// ---------------- Fines ----------------

Response Router::listFines(const Request&) const {
    return Response::ok(toJsonArray(service_.listFines()));
}

Response Router::memberFines(const Request&, const std::string& memberId) const {
    Member m;
    if (!service_.getMember(memberId, m)) return Response::error(404, "member not found");
    return Response::ok(toJsonArray(service_.memberFines(memberId)));
}

Response Router::overdueFines(const Request& req) const {
    int limit = 10;
    std::string l = req.queryParam("limit");
    if (!l.empty()) {
        try {
            limit = std::stoi(l);
        } catch (...) {
        }
    }
    return Response::ok(toJsonArray(service_.topOverdueFines(limit)));
}

Response Router::payFine(const Request&, const std::string& id) const {
    std::string err;
    if (!service_.payFine(id, err)) return Response::error(400, err);
    Fine f;
    service_.getFine(id, f);
    return Response::ok(f.toJson());
}

// ---------------- Reservations ----------------

Response Router::createReservation(const Request& req) const {
    std::string isbn, memberId;
    if (!getString(req.body, "isbn", isbn) || isbn.empty())
        return Response::error(400, "isbn is required");
    if (!getString(req.body, "member_id", memberId) || memberId.empty())
        return Response::error(400, "member_id is required");
    Reservation r;
    std::string err;
    if (!service_.reserveBook(isbn, memberId, r, err))
        return Response::error(400, err);
    int pos = service_.queuePosition(isbn, memberId);
    return Response::created("{\"reservation\":" + r.toJson() +
                              ",\"queue_position\":" + std::to_string(pos) + "}");
}

Response Router::reservationQueue(const Request&, const std::string& isbn) const {
    Book b;
    if (!service_.getBook(isbn, b)) return Response::error(404, "book not found");
    return Response::ok(toJsonArray(service_.queueFor(isbn)));
}

Response Router::cancelReservation(const Request&, const std::string& id) const {
    std::string err;
    if (!service_.cancelReservation(id, err)) return Response::error(400, err);
    return Response::ok(okJson("reservation cancelled"));
}

Response Router::serveNext(const Request&, const std::string& isbn) const {
    Loan loan;
    std::string err;
    if (!service_.serveNext(isbn, loan, err)) return Response::error(400, err);
    return Response::created(loan.toJson());
}
