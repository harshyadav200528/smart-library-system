#pragma once
// Model: Member — a library user. `role` is one of admin / librarian / member
// and drives the 3-level role-based access control in the API layer.

#include <string>

struct Member {
    std::string id;        // e.g. "M001"
    std::string name;
    std::string email;
    std::string role = "member";  // admin | librarian | member
    std::string joinedDate;       // YYYY-MM-DD
    int maxLoans = 5;

    bool isAdmin() const { return role == "admin"; }
    bool isLibrarian() const { return role == "librarian"; }
    bool canManage() const { return role == "admin" || role == "librarian"; }

    std::string toJson() const;
    std::string toCsv() const;  // header: id,name,email,role,joined_date,max_loans
    static bool fromCsv(const std::string& line, Member& out);
};
