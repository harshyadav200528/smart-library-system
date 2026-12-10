# Smart Library Management System — Design

## Overview

A full-stack library management system in C++17 with zero external
dependencies (standard library + POSIX sockets only). It exposes a REST API
from a custom raw-socket HTTP server, persists all state to CSV files in
real time, and implements its eight core data structures from scratch.

## Layered architecture (4 layers, 24 types)

```
┌─────────────────────────────────────────────────────────┐
│ API layer        HttpServer · Router · Request · Response│
├─────────────────────────────────────────────────────────┤
│ Backend layer    LibraryService · CsvStore · FineCalculator│
│                  (+ Operation, FineEntry, LibraryStats) │
├─────────────────────────────────────────────────────────┤
│ DSA Engine       AVLTree · HashTable · Trie · Graph ·    │
│                  MinHeap · Queue · Stack · LinkedList   │
├─────────────────────────────────────────────────────────┤
│ Models           Book · Member · Loan · Fine ·           │
│                  Reservation · Transaction              │
└─────────────────────────────────────────────────────────┘
```

### Models (6 structs)
Plain data types with `toJson()` (API output) and `toCsv()` / `fromCsv()`
(persistence). No business logic lives here.

| Type | Fields |
|---|---|
| `Book` | isbn, title, author, year, genre, copiesTotal, copiesAvailable |
| `Member` | id, name, email, role (admin/librarian/member), joinedDate, maxLoans |
| `Loan` | id, isbn, memberId, issueDate, dueDate, returnDate, fineAmount, status |
| `Fine` | id, loanId, memberId, amount, paid, issuedDate, dueDate |
| `Reservation` | id, isbn, memberId, reservedDate, status |
| `Transaction` | id, timestamp, type, detail, actorId |

### DSA Engine (8 structures, all written from scratch in `include/dsa/`)

| Structure | Used for | Core complexity |
|---|---|---|
| `AVLTree<K,V>` | Books indexed by lowercase title | insert/find/erase **O(log n)** |
| `HashTable<K,V>` | ISBN → book index; member id → index | insert/find/erase **O(1)** average, O(n) worst |
| `Trie` | Title/author prefix search | insert/search **O(L)** (L = key length); collecting matches O(P + M) |
| `Graph` | Related-book links (same author w=3, same genre w=2) | addEdge O(1); BFS recommendations **O(V + E)** |
| `MinHeap<T>` | Overdue-fine priority queue (earliest due date first) | push/pop **O(log n)**; top O(1) |
| `Queue<T>` | Per-book reservation waitlist (FIFO) | push/pop/front **O(1)** |
| `Stack<T>` | Undo history (inverse operations) | push/pop/top **O(1)** |
| `LinkedList<T>` | Append-only transaction log | push_back **O(1)**; scan O(n) |

Every structure is exercised by the service — none is dead code — and each
has dedicated unit tests in `tests/test_main.cpp`.

### Backend layer
- **`LibraryService`** — owns all state and enforces the rules: issue
  (availability, loan limit, no duplicate active loan), return (fine
  computation), renew (extends due date by 14 days from the current due
  date; overdue loans cannot be renewed), reservations (FIFO waitlist),
  undo (inverse operation per mutating call), statistics.
- **`CsvStore`** — loads/saves `books.csv`, `members.csv`, `loans.csv`,
  `fines.csv`, `reservations.csv`. Every mutation persists immediately
  ("real-time CSV persistence"); files are re-read at startup.
- **`FineCalculator`** — pure policy: $2.00/day overdue, capped at
  $100.00 per loan, 14-day loan period. All O(1).
- **`Operation` / `FineEntry` / `LibraryStats`** — undo record, heap entry
  (ordered by due date), and aggregate statistics.

### API layer
- **`HttpServer`** — raw POSIX sockets (`socket`/`bind`/`listen`/`accept`),
  one thread per connection, `Connection: close`. Parses the request line,
  headers and `Content-Length` bodies; no framework.
- **`Router`** — 34 routes (see README). Patterns use `:param` segments;
  static segments are matched before parameters. Role enforcement from the
  `X-Role` header against a 3-level hierarchy (member 1 < librarian 2 <
  admin 3); `X-User-Id` identifies the caller.
- **`Request` / `Response`** — parsed request and JSON response value types.

```
Client ── HTTP ──► HttpServer ── Request ──► Router ──► LibraryService
                                                          │  ├─ DSA Engine
                                                          │  └─ CsvStore ──► data/*.csv
```

## Data-structure choices

- **ISBN search is the hot path** (every issue/return starts there), so it
  gets the hash table: O(1) average.
- **Title search** needs ordering and substring matching, so titles live in
  an AVL tree: O(log n) exact lookup, O(n) substring scan over the sorted
  inorder traversal, and the tree stays balanced under sorted insertions
  (verified in tests: 100 sorted keys → height ≤ 12).
- **Prefix search** ("type-ahead") is a Trie: O(L) to reach the prefix node,
  then a subtree walk to collect matches.
- **Recommendations** are a graph because "related" is a relationship, not
  a key: BFS from the book node, strongest edges first, depth ≤ 2.
- **Overdue fines** are a min-heap keyed by due date so the most-overdue
  fine is always served first without a full sort.
- **Waitlists** are queues because fairness is FIFO by definition.
- **Undo** is a stack because only the most recent operation can be
  undone; each entry stores the inverse (snapshot / previous due date /
  created fine id).
- **Transaction log** is a linked list because it is append-only and
  replayed in insertion order.

## Complexity table — core operations

| Operation | Complexity | Notes |
|---|---|---|
| Book lookup by ISBN | O(1) avg | HashTable |
| Book lookup by title | O(log n) | AVL tree |
| Title substring search | O(n) | inorder scan |
| Prefix search | O(P + M) | Trie walk + collect |
| Related books | O(V + E) | BFS, depth ≤ 2 |
| Add / remove book | O(log n) + O(n) rebuild | index insert + graph rebuild* |
| Issue book | O(1) avg | hash lookups + vector append |
| Return book | O(1) avg + O(1) fine | fine is O(1) date arithmetic |
| Renew loan | O(n) | linear loan scan by id |
| Fine calculation | O(1) | days × rate, capped |
| Most-overdue fines | O(f log f) | heap build + pop |
| Reserve / serve next | O(1) | queue push/pop |
| Undo | O(1) amortised | stack pop + inverse apply |
| List books/members/loans | O(n) | full scan |
| CSV save | O(n) | rewrite whole file per mutation |
| CSV load at startup | O(n) | one pass per file |

\* The graph is rebuilt from scratch on book add/remove (O(n²) pairwise
author/genre comparison). At catalogue scale (tens of books) this is
negligible; a production system would maintain edges incrementally.

## Persistence

- `data/books.csv`, `members.csv`, `loans.csv`, `fines.csv`,
  `reservations.csv` — header row + one row per record.
- Saved on every mutation (issue, return, renew, fine payment,
  reservation, add/update/delete). Startup reloads them and rebuilds all
  eight indexes from the file contents.
- Seed data: 20 books, 5 members (1 admin, 1 librarian, 3 members),
  no active loans.

## Roles & access control

| Role | Level | Can |
|---|---|---|
| member | 1 | Read catalogue/loans/fines; reserve; pay own fines; login |
| librarian | 2 | Everything a member can, plus book CRUD, issue/return/renew, serve waitlist, undo, view transactions |
| admin | 3 | Everything a librarian can, plus member CRUD |

Enforced in `Router::dispatch()` before any handler runs; a member
attempting a librarian endpoint gets HTTP 403 (verified in end-to-end
tests).

## Concurrency

One thread per connection; the service is not internally locked. Correct
for the intended single-operator / demo deployment. A production deployment
would add a mutex around `LibraryService` mutations.

## What is intentionally not claimed

- No real authentication: `X-Role` / `X-User-Id` headers are a demo-grade
  token scheme, not a login system. `POST /api/auth/login` only looks up
  a member and returns a `member_id:role` token string.
- No TLS, no rate limiting, no pagination on list endpoints.
- CSV is the database: no indexes survive a restart beyond what is rebuilt
  from the files (which is all of them).
