#pragma once
// Router — maps (method, path pattern) to handlers with role enforcement.
// Patterns use `:name` segments, e.g. /api/books/:isbn.
// Roles: 0 = any, 1 = member, 2 = librarian, 3 = admin (hierarchy).
// The role comes from the X-Role request header; X-User-Id identifies the
// calling member. This is a demo-grade token scheme, not production auth.

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "backend/library_service.h"

struct Request {
    std::string method;
    std::string path;
    std::map<std::string, std::string> query;
    std::map<std::string, std::string> headers;  // keys lower-cased
    std::string body;

    std::string header(const std::string& name) const {
        auto it = headers.find(name);
        return it == headers.end() ? "" : it->second;
    }
    std::string queryParam(const std::string& name,
                           const std::string& fallback = "") const {
        auto it = query.find(name);
        return it == query.end() ? fallback : it->second;
    }
};

struct Response {
    int status = 200;
    std::string body;  // JSON
    static Response ok(const std::string& jsonBody) {
        return Response{200, jsonBody};
    }
    static Response created(const std::string& jsonBody) {
        return Response{201, jsonBody};
    }
    static Response error(int status, const std::string& message);
};

using Handler = std::function<Response(const Request&,
                                       const std::map<std::string, std::string>&)>;

class Router {
public:
    explicit Router(LibraryService& service) : service_(service) { registerRoutes(); }

    // Dispatch a parsed request. Always returns a Response (never throws).
    Response dispatch(const Request& req) const;

    int routeCount() const { return static_cast<int>(routes_.size()); }

private:
    struct Route {
        std::string method;
        std::string pattern;
        int minRole;  // 0 any, 1 member, 2 librarian, 3 admin
        Handler handler;
    };

    LibraryService& service_;
    std::vector<Route> routes_;

    void add(const std::string& method, const std::string& pattern, int minRole,
             Handler handler) {
        routes_.push_back(Route{method, pattern, minRole, std::move(handler)});
    }

    void registerRoutes();

    static int roleLevel(const std::string& role);
    static bool matchPattern(const std::string& pattern, const std::string& path,
                             std::map<std::string, std::string>& params);
    static std::vector<std::string> splitPath(const std::string& path);
    static std::string urlDecode(const std::string& s);

    // Handler helpers (bound to service_)
    Response listBooks(const Request& req) const;
    Response getBook(const Request& req, const std::string& isbn) const;
    Response createBook(const Request& req) const;
    Response updateBook(const Request& req, const std::string& isbn) const;
    Response deleteBook(const Request& req, const std::string& isbn) const;
    Response searchBooks(const Request& req) const;
    Response prefixBooks(const Request& req) const;
    Response relatedBooks(const Request& req, const std::string& isbn) const;

    Response listMembers(const Request& req) const;
    Response getMember(const Request& req, const std::string& id) const;
    Response createMember(const Request& req) const;
    Response updateMember(const Request& req, const std::string& id) const;
    Response deleteMember(const Request& req, const std::string& id) const;

    Response listLoans(const Request& req) const;
    Response getLoan(const Request& req, const std::string& id) const;
    Response memberLoans(const Request& req, const std::string& memberId) const;
    Response overdueLoans(const Request& req) const;
    Response issueLoan(const Request& req) const;
    Response returnLoan(const Request& req) const;
    Response renewLoan(const Request& req) const;

    Response listFines(const Request& req) const;
    Response memberFines(const Request& req, const std::string& memberId) const;
    Response overdueFines(const Request& req) const;
    Response payFine(const Request& req, const std::string& id) const;

    Response createReservation(const Request& req) const;
    Response reservationQueue(const Request& req, const std::string& isbn) const;
    Response cancelReservation(const Request& req, const std::string& id) const;
    Response serveNext(const Request& req, const std::string& isbn) const;

    Response login(const Request& req) const;
    Response me(const Request& req) const;
    Response undo(const Request& req) const;
    Response transactions(const Request& req) const;
    Response stats(const Request& req) const;
    Response health(const Request& req) const;
};
