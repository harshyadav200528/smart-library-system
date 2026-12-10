// Unit + service tests for the Smart Library Management System.
// Plain asserts, no test framework. Run via CTest or directly:
//   ./build/smart-library-tests
// Exit code 0 = all tests passed.

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "backend/fine_calculator.h"
#include "backend/library_service.h"
#include "dsa/avl_tree.h"
#include "dsa/graph.h"
#include "dsa/hash_table.h"
#include "dsa/linked_list.h"
#include "dsa/min_heap.h"
#include "dsa/queue.h"
#include "dsa/stack.h"
#include "dsa/trie.h"

namespace {

int g_checks = 0;
int g_failures = 0;
std::string g_currentTest;

#define CHECK(cond)                                                     \
    do {                                                                \
        ++g_checks;                                                     \
        if (!(cond)) {                                                  \
            ++g_failures;                                               \
            std::printf("  FAIL [%s] line %d: %s\n", g_currentTest.c_str(), \
                        __LINE__, #cond);                               \
        }                                                               \
    } while (0)

#define TEST(name)                        \
    do {                                  \
        g_currentTest = (name);           \
        std::printf("test: %s\n", name);  \
    } while (0)

void testAvl() {
    TEST("avl_tree");
    AVLTree<std::string, int> t;
    // Insert sorted keys — a plain BST would degenerate; AVL must stay balanced.
    for (int i = 0; i < 100; ++i) t.insert("key" + std::to_string(i), i);
    CHECK(t.size() == 100);
    CHECK(t.height() <= 12);  // log2(100) ~ 7; AVL bound is ~1.44*log2(n)
    int v = -1;
    CHECK(t.find("key42", v) && v == 42);
    CHECK(!t.find("missing", v));
    auto sorted = t.inorder();
    CHECK(sorted.size() == 100);
    for (size_t i = 1; i < sorted.size(); ++i) CHECK(sorted[i - 1].first < sorted[i].first);
    t.erase("key42");
    CHECK(t.size() == 99);
    CHECK(!t.find("key42", v));
    CHECK(t.find("key43", v) && v == 43);
    auto hits = t.findContaining("key9");
    CHECK(!hits.empty());  // key9, key90..key99
    for (const auto& kv : hits) CHECK(kv.first.find("key9") != std::string::npos);
}

void testHashTable() {
    TEST("hash_table");
    HashTable<std::string, int> h;
    for (int i = 0; i < 1000; ++i) h.insert("isbn-" + std::to_string(i), i);
    CHECK(h.size() == 1000);
    CHECK(h.loadFactor() <= 0.8);  // rehashing keeps the table sparse
    int v = -1;
    CHECK(h.find("isbn-999", v) && v == 999);
    CHECK(!h.find("isbn-1000", v));
    h.insert("isbn-999", 42);  // replace
    CHECK(h.find("isbn-999", v) && v == 42);
    CHECK(h.size() == 1000);
    CHECK(h.erase("isbn-999"));
    CHECK(!h.contains("isbn-999"));
    CHECK(h.size() == 999);
}

void testTrie() {
    TEST("trie");
    Trie t;
    t.insert("Clean Code", "ISBN-1");
    t.insert("Clean Architecture", "ISBN-2");
    t.insert("C Programming", "ISBN-3");
    t.insert("Design Patterns", "ISBN-4");
    auto clean = t.searchPrefix("clean");
    CHECK(clean.size() == 2);
    auto c = t.searchPrefix("c");
    CHECK(c.size() == 3);
    CHECK(t.searchPrefix("xyz").empty());
    CHECK(t.searchExact("clean code"));
    CHECK(!t.searchExact("clean"));
    t.erase("Clean Code", "ISBN-1");
    CHECK(t.searchPrefix("clean").size() == 1);
}

void testGraph() {
    TEST("graph");
    Graph g;
    g.addEdge(0, 1, 3.0);
    g.addEdge(1, 2, 2.0);
    g.addEdge(0, 3, 1.0);
    g.addEdge(3, 4, 2.0);
    CHECK(g.nodeCount() == 5);
    CHECK(g.edgeCount() == 4);
    CHECK(g.hasEdge(0, 1));
    CHECK(!g.hasEdge(0, 2));
    auto recs = g.bfs(0, 2);
    CHECK(recs.size() == 4);  // 1, 3 at depth 1; 2, 4 at depth 2
    CHECK(recs[0] == 1);      // strongest edge first
    auto none = g.bfs(99, 2);
    CHECK(none.empty());
}

void testMinHeap() {
    TEST("min_heap");
    MinHeap<int> h;
    for (int v : {5, 1, 9, 3, 7}) h.push(v);
    CHECK(h.size() == 5);
    CHECK(h.top() == 1);
    std::vector<int> out;
    while (!h.empty()) out.push_back(h.pop());
    CHECK((out == std::vector<int>{1, 3, 5, 7, 9}));
    // FineEntry ordering: earliest due date pops first.
    MinHeap<FineEntry> fh;
    fh.push(FineEntry{"2026-02-01", "F2"});
    fh.push(FineEntry{"2026-01-10", "F1"});
    fh.push(FineEntry{"2026-01-20", "F3"});
    CHECK(fh.pop().fineId == "F1");
    CHECK(fh.pop().fineId == "F3");
    CHECK(fh.pop().fineId == "F2");
}

void testQueueStackList() {
    TEST("queue_stack_linkedlist");
    Queue<std::string> q;
    q.push("first");
    q.push("second");
    q.push("third");
    CHECK(q.front() == "first");
    CHECK(q.pop() == "first");
    CHECK(q.position("third") == 2);
    CHECK(q.size() == 2);

    Stack<int> s;
    s.push(1);
    s.push(2);
    CHECK(s.top() == 2);
    CHECK(s.pop() == 2);
    CHECK(s.pop() == 1);
    CHECK(s.empty());

    LinkedList<std::string> l;
    l.push_back("a");
    l.push_back("b");
    l.push_back("c");
    CHECK(l.size() == 3);
    auto last2 = l.last(2);
    CHECK((last2 == std::vector<std::string>{"b", "c"}));
    CHECK(l.toVector().front() == "a");
}

void testFineCalculator() {
    TEST("fine_calculator");
    CHECK(FineCalculator::daysOverdue("2026-01-15", "2026-01-15") == 0);
    CHECK(FineCalculator::daysOverdue("2026-01-15", "2026-01-10") == 0);
    CHECK(FineCalculator::daysOverdue("2026-01-01", "2026-01-11") == 10);
    CHECK(FineCalculator::calculate("2026-01-01", "2026-01-11") == 20.0);  // 10d * $2
    CHECK(FineCalculator::calculate("2026-01-01", "2026-01-02") == 2.0);
    CHECK(FineCalculator::calculate("2026-01-01", "2026-06-01") == 100.0);  // capped
    CHECK(FineCalculator::dueDateFor("2026-01-01") == "2026-01-15");  // +14 days
    CHECK(FineCalculator::dueDateFor("2026-12-20") == "2027-01-03");  // year rollover
}

void writeFile(const std::filesystem::path& p, const std::string& content) {
    std::ofstream out(p);
    out << content;
}

void testServiceFlow() {
    TEST("service_issue_return_flow");
    namespace fs = std::filesystem;
    fs::path dir = fs::temp_directory_path() / "sls-test-data";
    fs::create_directories(dir);
    writeFile(dir / "books.csv",
              "isbn,title,author,year,genre,copies_total,copies_available\n"
              "ISBN-1,Clean Code,Robert C. Martin,2008,Programming,2,2\n"
              "ISBN-2,Clean Architecture,Robert C. Martin,2017,Programming,1,1\n"
              "ISBN-3,Design Patterns,Erich Gamma,1994,Programming,1,1\n");
    writeFile(dir / "members.csv",
              "id,name,email,role,joined_date,max_loans\n"
              "M001,Admin User,admin@example.com,admin,2025-01-01,10\n"
              "M002,Member One,one@example.com,member,2025-01-01,1\n"
              "M003,Member Two,two@example.com,member,2025-01-01,5\n");
    writeFile(dir / "loans.csv",
              "id,isbn,member_id,issue_date,due_date,return_date,fine_amount,status\n");
    writeFile(dir / "fines.csv", "id,loan_id,member_id,amount,paid,issued_date,due_date\n");
    writeFile(dir / "reservations.csv", "id,isbn,member_id,reserved_date,status\n");

    LibraryService svc(dir.string());
    CHECK(svc.load());
    CHECK(svc.listBooks().size() == 3);
    CHECK(svc.listMembers().size() == 3);

    // ISBN hash lookup + title AVL search + Trie prefix search
    Book b;
    CHECK(svc.getBook("ISBN-1", b) && b.title == "Clean Code");
    CHECK(!svc.getBook("NOPE", b));
    CHECK(svc.searchTitle("clean").size() == 2);
    CHECK(svc.prefixSearch("cle").size() == 2);
    CHECK(svc.prefixSearch("robert").size() == 2);  // author prefix
    // Graph recommendations: same author -> related
    auto rel = svc.relatedBooks("ISBN-1");
    CHECK(!rel.empty());
    CHECK(rel[0].isbn == "ISBN-2");

    // Issue flow
    std::string err;
    Loan loan;
    CHECK(svc.issueBook("ISBN-1", "M002", loan, err));
    CHECK(svc.getBook("ISBN-1", b) && b.copiesAvailable == 1);
    CHECK(svc.activeLoanCount("M002") == 1);
    // Loan limit (max_loans = 1 for M002)
    Loan loan2;
    CHECK(!svc.issueBook("ISBN-3", "M002", loan2, err));
    // Same member cannot borrow the same book twice
    CHECK(!svc.issueBook("ISBN-1", "M002", loan2, err));
    // Second copy goes to another member
    CHECK(svc.issueBook("ISBN-1", "M003", loan2, err));
    CHECK(svc.getBook("ISBN-1", b) && b.copiesAvailable == 0);
    // No copies left -> issue fails, reservation works
    Loan loan3;
    CHECK(!svc.issueBook("ISBN-1", "M001", loan3, err));
    Reservation r;
    CHECK(svc.reserveBook("ISBN-1", "M001", r, err));
    CHECK(svc.queuePosition("ISBN-1", "M001") == 1);
    CHECK(svc.queueFor("ISBN-1").size() == 1);

    // Return on time -> no fine
    double fine = -1;
    CHECK(svc.returnBook(loan.id, fine, err));
    CHECK(fine == 0.0);
    CHECK(svc.getBook("ISBN-1", b) && b.copiesAvailable == 1);
    // Serve the waiting reservation
    Loan served;
    CHECK(svc.serveNext("ISBN-1", served, err));
    CHECK(served.memberId == "M001");
    CHECK(svc.queueFor("ISBN-1").empty());

    // Renew extends the due date
    std::string prevDue = served.dueDate;
    CHECK(svc.renewLoan(served.id, err));
    Loan renewed;
    CHECK(svc.getLoan(served.id, renewed));
    CHECK(renewed.dueDate != prevDue);

    // Undo the renew, then undo the serve-issue
    CHECK(svc.undo(err));
    CHECK(svc.getLoan(served.id, renewed));
    CHECK(renewed.dueDate == prevDue);
    CHECK(svc.undo(err));  // undoes the serveNext issue
    CHECK(svc.activeLoanCount("M001") == 0);

    // CSV persistence: reload from disk and confirm state survived
    LibraryService svc2(dir.string());
    CHECK(svc2.load());
    CHECK(svc2.getBook("ISBN-1", b) && b.copiesAvailable == 1);
    CHECK(svc2.listLoans().size() == svc.listLoans().size());

    // Stats
    auto st = svc.stats();
    CHECK(st.totalBooks == 3);
    CHECK(st.totalMembers == 3);
    CHECK(st.activeLoans >= 1);  // loan2 (M003) still active

    fs::remove_all(dir);
}

}  // namespace

int main() {
    testAvl();
    testHashTable();
    testTrie();
    testGraph();
    testMinHeap();
    testQueueStackList();
    testFineCalculator();
    testServiceFlow();
    std::printf("\n%d checks, %d failures\n", g_checks, g_failures);
    if (g_failures == 0) std::printf("ALL TESTS PASSED\n");
    return g_failures == 0 ? 0 : 1;
}
