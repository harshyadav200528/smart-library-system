#pragma once
// Transaction — one append-only log entry (issue, return, fine, reservation,
// undo, ...). Stored in the Linked List transaction log and exposed via
// GET /api/transactions. Not persisted to CSV (rebuilt each run).

#include <string>

struct Transaction {
    std::string id;         // e.g. "T0001"
    std::string timestamp;  // YYYY-MM-DD HH:MM:SS
    std::string type;       // issue | return | renew | fine | reserve | ...
    std::string detail;     // human-readable summary
    std::string actorId;    // member id that performed it (may be empty)

    std::string toJson() const;
};
