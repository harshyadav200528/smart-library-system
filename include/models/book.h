#pragma once
// Model: Book — one catalogue entry.
// Indexed three ways by the service: ISBN (hash table), title (AVL tree),
// title/author prefix (Trie).

#include <string>

struct Book {
    std::string isbn;
    std::string title;
    std::string author;
    int year = 0;
    std::string genre;
    int copiesTotal = 1;
    int copiesAvailable = 1;

    bool available() const { return copiesAvailable > 0; }

    std::string toJson() const;
    std::string toCsv() const;                 // header: isbn,title,author,year,genre,copies_total,copies_available
    static bool fromCsv(const std::string& line, Book& out);
};
