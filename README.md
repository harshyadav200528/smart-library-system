# Smart Library Management System

A full-stack library management system in **C++17 with zero external
dependencies** (standard library + POSIX sockets only). It implements 8
core data structures from scratch, a 4-layer OOP design, a custom
raw-socket HTTP server, and a REST API with role-based access — with
real-time CSV persistence.

- **3,680 lines** of C++ (headers + sources + tests, counted with `wc -l`)
- **8 data structures from scratch**: AVL Tree, Hash Table, Trie, Graph,
  Min-Heap, Queue, Stack, Linked List
- **34 REST endpoints**, 3 role levels (admin / librarian / member)
- **207 test checks, 0 failures** (`ctest`); end-to-end verified with
  `curl` against the live server (see [Verification](#verification))

## Quick start

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
./build/smart-library --port 8080 --data data
```

Then, in another terminal:

```bash
curl http://127.0.0.1:8080/api/health
curl http://127.0.0.1:8080/api/books | head -c 400
```

Options: `--port N` (default 8080), `--data DIR` (default `data`),
`--help`.

## Roles

Send the caller's role (and id) as headers. Demo-grade token scheme —
see `docs/DESIGN.md` for the caveats.

| Header | Example |
|---|---|
| `X-Role` | `admin`, `librarian`, or `member` (default: `member`) |
| `X-User-Id` | `M001` (for `/api/auth/me`) |

| Role | Level | Permissions |
|---|---|---|
| member | 1 | Read catalogue/loans/fines; reserve books; pay fines |
| librarian | 2 | + book CRUD, issue/return/renew, serve waitlist, undo, transactions |
| admin | 3 | + member CRUD |

## Endpoints (34)

### System
| Method | Endpoint | Role |
|---|---|---|
| GET | `/api/health` | any |
| GET | `/api/stats` | member |
| GET | `/api/transactions?limit=N` | librarian |
| POST | `/api/undo` | librarian |

### Auth
| Method | Endpoint | Role |
|---|---|---|
| POST | `/api/auth/login` `{"member_id":"M001"}` | any |
| GET | `/api/auth/me` | member |

### Books
| Method | Endpoint | Role |
|---|---|---|
| GET | `/api/books` | member |
| GET | `/api/books/:isbn` | member |
| GET | `/api/books/search?q=clean` | member |
| GET | `/api/books/prefix?prefix=cle` | member |
| GET | `/api/books/:isbn/related` | member |
| POST | `/api/books` | librarian |
| PUT | `/api/books/:isbn` | librarian |
| DELETE | `/api/books/:isbn` | librarian |

### Members
| Method | Endpoint | Role |
|---|---|---|
| GET | `/api/members` | member |
| GET | `/api/members/:id` | member |
| POST | `/api/members` | admin |
| PUT | `/api/members/:id` | admin |
| DELETE | `/api/members/:id` | admin |

### Loans
| Method | Endpoint | Role |
|---|---|---|
| GET | `/api/loans` | member |
| GET | `/api/loans/overdue` | member |
| GET | `/api/loans/:id` | member |
| GET | `/api/loans/member/:memberId` | member |
| POST | `/api/loans/issue` `{"isbn","member_id"}` | librarian |
| POST | `/api/loans/return` `{"loan_id"}` | librarian |
| POST | `/api/loans/renew` `{"loan_id"}` | librarian |

### Fines
| Method | Endpoint | Role |
|---|---|---|
| GET | `/api/fines` | member |
| GET | `/api/fines/overdue?limit=10` | member |
| GET | `/api/fines/member/:memberId` | member |
| POST | `/api/fines/:id/pay` | member |

### Reservations (waitlist)
| Method | Endpoint | Role |
|---|---|---|
| POST | `/api/reservations` `{"isbn","member_id"}` | member |
| GET | `/api/reservations/:isbn` | member |
| DELETE | `/api/reservations/:id` | member |
| POST | `/api/reservations/:isbn/next` | librarian |

## How the pieces fit

| Data structure | Used for | Complexity |
|---|---|---|
| AVL Tree | Books by title | O(log n) lookup |
| Hash Table | ISBN → book, member id → member | O(1) average search |
| Trie | Title/author prefix search | O(L) per key |
| Graph | Related-book recommendations (BFS) | O(V + E) |
| Min-Heap | Overdue-fine priority (earliest due first) | O(log n) push/pop |
| Queue | Reservation waitlists (FIFO) | O(1) |
| Stack | Undo history | O(1) |
| Linked List | Transaction log | O(1) append |

Loan period is 14 days; overdue fines are **$2.00/day, capped at
$100.00** per loan. Full design, class diagram and complexity table:
[`docs/DESIGN.md`](docs/DESIGN.md).

## Persistence

All state lives in `data/*.csv` and is saved on **every mutation**
(issue, return, renew, fine payment, reservation, add/update/delete) and
reloaded at startup, rebuilding all indexes. Seed data: 20 books,
5 members (M001 admin, M002 librarian, M003–M005 members), no active
loans.

## Tests

```bash
cmake --build build -j4
./build/smart-library-tests   # or: ctest --test-dir build --output-on-failure
```

Covers AVL balancing (100 sorted keys, height ≤ 12), hash-table rehashing
(1,000 keys, load factor ≤ 0.8), Trie prefix search, Graph BFS, Min-Heap
ordering, Queue/Stack/LinkedList, fine calculation (including the $100
cap and year rollover), and the full issue → reserve → return → serve →
renew → undo service flow with CSV reload.

## Verification

End-to-end run on 2026-12-10 against a copy of the seed data on port
18080 (server started with `--data /tmp/sls-e2e-data`, seed CSVs in
`data/` untouched). A loan seeded overdue (due 2026-11-15, returned
2026-12-10) was charged exactly **$50.00 = 25 days × $2.00**:

```
GET  /api/health                    -> {"status":"ok","service":"smart-library-system","version":"1.0.0"}
GET  /api/books                     -> 20 books
GET  /api/books/978-0132350884      -> Clean Code, 4 copies, 3 available
GET  /api/books/search?q=clean      -> ["Clean Architecture", "Clean Code"]
GET  /api/books/prefix?prefix=cle   -> ["Clean Architecture", "Clean Code"]
GET  /api/books/978-0132350884/related -> ["Clean Architecture", "Effective Java", ...]
GET  /api/loans/overdue             -> [L0001, due 2026-11-15, status overdue]
POST /api/loans/return {L0001}      -> fine_charged 50.0, loan returned
GET  /api/fines                     -> [F0001, $50, unpaid]
POST /api/fines/F0001/pay           -> paid: true
POST /api/loans/issue               -> L0002, due 2026-12-24
POST /api/reservations + /next      -> queue position 1, then served as L0004
POST /api/undo                      -> {"ok":true,"message":"undid last operation"}
POST /api/books as member           -> 403 forbidden (role enforcement works)
GET  /api/stats                     -> 20 books, 47 copies, 5 members
```

CSV files on disk (`loans.csv`, `fines.csv`, `reservations.csv`) were
confirmed updated after the run. Tests: **207 checks, 0 failures**.

## Project layout

```
include/dsa/        AVL, hash table, trie, graph, min-heap, queue, stack, linked list
include/models/     Book, Member, Loan, Fine, Reservation, Transaction
include/backend/    LibraryService, CsvStore, FineCalculator, date utils
include/api/        HttpServer, Router, JSON helpers
src/                models.cpp, csv_store.cpp, library_service.cpp,
                    http_server.cpp, router.cpp, main.cpp
tests/              test_main.cpp
data/               books.csv (20), members.csv (5), loans/fines/reservations.csv
docs/               DESIGN.md
```
