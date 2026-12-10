#pragma once
// LibraryService — the Backend layer.
// Owns all state, enforces business rules (issue/return/renew, fines,
// reservations, undo) and persists every mutation to CSV immediately.
// All eight DSA structures live here and are genuinely used:
//   HashTable  ISBN -> book index            O(1) average search
//   AVLTree    lowercase title -> ISBN        O(log n) title lookup
//   Trie       title/author prefix -> ISBNs   O(L) prefix search
//   Graph      book <-> related book links   BFS recommendations
//   MinHeap    unpaid fines by due date      most-overdue first
//   Queue      per-book reservation waitlist FIFO
//   Stack      undo history (inverse operations)
//   LinkedList append-only transaction log

#include <map>
#include <string>
#include <vector>

#include "backend/csv_store.h"
#include "backend/date_utils.h"
#include "backend/fine_calculator.h"
#include "dsa/avl_tree.h"
#include "dsa/graph.h"
#include "dsa/hash_table.h"
#include "dsa/linked_list.h"
#include "dsa/min_heap.h"
#include "dsa/queue.h"
#include "dsa/stack.h"
#include "dsa/trie.h"
#include "models/book.h"
#include "models/fine.h"
#include "models/loan.h"
#include "models/member.h"
#include "models/reservation.h"
#include "models/transaction.h"

// One undoable action. `kind` is one of: add_book, remove_book, issue,
// return, renew, reserve, pay_fine.
struct Operation {
    std::string kind;
    std::string isbn;
    std::string memberId;
    std::string loanId;
    std::string fineId;
    std::string reservationId;
    std::string prevDueDate;   // for renew undo
    Book bookSnapshot;         // for remove_book undo
    double fineAmount = 0.0;   // for return undo
};

// Entry in the overdue-fine priority queue: earliest due date first.
struct FineEntry {
    std::string dueDate;
    std::string fineId;
    bool operator<(const FineEntry& o) const {
        if (dueDate != o.dueDate) return dueDate < o.dueDate;
        return fineId < o.fineId;
    }
};

struct LibraryStats {
    int totalBooks = 0;
    int totalCopies = 0;
    int copiesAvailable = 0;
    int totalMembers = 0;
    int activeLoans = 0;
    int overdueLoans = 0;
    int unpaidFines = 0;
    double unpaidFineAmount = 0.0;
    int waitingReservations = 0;
    int totalTransactions = 0;
};

class LibraryService {
public:
    explicit LibraryService(std::string dataDir);
    bool load();  // load CSVs and rebuild all indexes

    // ---- Books ----
    std::vector<Book> listBooks() const { return books_; }
    bool getBook(const std::string& isbn, Book& out) const;
    bool addBook(const Book& book, std::string& err);
    bool updateBook(const std::string& isbn, const Book& book, std::string& err);
    bool removeBook(const std::string& isbn, std::string& err);
    std::vector<Book> searchTitle(const std::string& query) const;
    std::vector<Book> prefixSearch(const std::string& prefix) const;
    std::vector<Book> relatedBooks(const std::string& isbn, int limit = 5) const;

    // ---- Members ----
    std::vector<Member> listMembers() const { return members_; }
    bool getMember(const std::string& id, Member& out) const;
    bool addMember(const Member& member, std::string& err);
    bool updateMember(const std::string& id, const Member& member, std::string& err);
    bool removeMember(const std::string& id, std::string& err);
    int activeLoanCount(const std::string& memberId) const;

    // ---- Loans ----
    bool issueBook(const std::string& isbn, const std::string& memberId,
                   Loan& out, std::string& err);
    bool returnBook(const std::string& loanId, double& fineCharged,
                    std::string& err);
    bool renewLoan(const std::string& loanId, std::string& err);
    bool getLoan(const std::string& id, Loan& out) const;
    std::vector<Loan> listLoans() const { return loans_; }
    std::vector<Loan> memberLoans(const std::string& memberId) const;
    std::vector<Loan> overdueLoans() const;

    // ---- Fines ----
    std::vector<Fine> listFines() const { return fines_; }
    std::vector<Fine> memberFines(const std::string& memberId) const;
    bool getFine(const std::string& id, Fine& out) const;
    bool payFine(const std::string& fineId, std::string& err);
    // Most-overdue unpaid fines first (Min-Heap order). O(f log f)
    std::vector<Fine> topOverdueFines(int limit) const;

    // ---- Reservations / waitlist queue ----
    bool reserveBook(const std::string& isbn, const std::string& memberId,
                     Reservation& out, std::string& err);
    std::vector<Reservation> queueFor(const std::string& isbn) const;
    bool cancelReservation(const std::string& reservationId, std::string& err);
    bool serveNext(const std::string& isbn, Loan& out, std::string& err);
    int queuePosition(const std::string& isbn, const std::string& memberId) const;

    // ---- Undo & audit ----
    bool undo(std::string& err);
    size_t undoDepth() const { return history_.size(); }
    std::vector<Transaction> recentTransactions(size_t count) const;

    LibraryStats stats() const;

private:
    CsvStore store_;
    std::vector<Book> books_;
    std::vector<Member> members_;
    std::vector<Loan> loans_;
    std::vector<Fine> fines_;
    std::vector<Reservation> reservations_;

    HashTable<std::string, int> isbnIndex_;
    HashTable<std::string, int> memberIndex_;
    AVLTree<std::string, std::string> titleIndex_;  // lowercase title -> isbn
    Trie trie_;
    Graph graph_;
    std::map<std::string, Queue<Reservation>> waitlists_;
    Stack<Operation> history_;
    LinkedList<Transaction> txnLog_;

    int loanCounter_ = 0;
    int fineCounter_ = 0;
    int reservationCounter_ = 0;
    int txnCounter_ = 0;

    void rebuildIndexes();
    void rebuildGraph();
    void rebuildWaitlists();

    int bookIndex(const std::string& isbn) const;
    int memberIndex(const std::string& id) const;
    int loanIndex(const std::string& id) const;
    int fineIndex(const std::string& id) const;
    int reservationIndex(const std::string& id) const;

    std::string nextId(const std::string& prefix, int& counter);
    void log(const std::string& type, const std::string& detail,
             const std::string& actorId);
    void persistBooks() { store_.saveBooks(books_); }
    void persistMembers() { store_.saveMembers(members_); }
    void persistLoans() { store_.saveLoans(loans_); }
    void persistFines() { store_.saveFines(fines_); }
    void persistReservations() { store_.saveReservations(reservations_); }

    static int numericSuffix(const std::string& id);
};
