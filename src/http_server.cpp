#include "api/http_server.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstring>
#include <iostream>
#include <thread>

namespace {

std::string reasonPhrase(int status) {
    switch (status) {
        case 200: return "OK";
        case 201: return "Created";
        case 400: return "Bad Request";
        case 401: return "Unauthorized";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 500: return "Internal Server Error";
        default: return "OK";
    }
}

std::string toLower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool sendAll(int fd, const std::string& data) {
    size_t sent = 0;
    while (sent < data.size()) {
        ssize_t n = ::send(fd, data.data() + sent, data.size() - sent, 0);
        if (n <= 0) return false;
        sent += static_cast<size_t>(n);
    }
    return true;
}

// Read until `delim` appears or the peer closes. Returns false on error.
bool readUntil(int fd, std::string& buf, const std::string& delim) {
    char chunk[4096];
    while (buf.find(delim) == std::string::npos) {
        ssize_t n = ::recv(fd, chunk, sizeof chunk, 0);
        if (n < 0) return false;
        if (n == 0) return false;  // peer closed before full headers
        buf.append(chunk, static_cast<size_t>(n));
        if (buf.size() > 1 << 20) return false;  // 1 MiB header cap
    }
    return true;
}

}  // namespace

bool HttpServer::start() {
    listenFd_ = ::socket(AF_INET, SOCK_STREAM, 0);
    if (listenFd_ < 0) return false;
    int opt = 1;
    ::setsockopt(listenFd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof opt);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(static_cast<uint16_t>(port_));
    if (::bind(listenFd_, reinterpret_cast<sockaddr*>(&addr), sizeof addr) < 0) {
        ::close(listenFd_);
        listenFd_ = -1;
        return false;
    }
    if (::listen(listenFd_, 32) < 0) {
        ::close(listenFd_);
        listenFd_ = -1;
        return false;
    }
    running_ = true;
    std::cout << "Smart Library API listening on port " << port_ << "\n";
    while (running_) {
        int client = ::accept(listenFd_, nullptr, nullptr);
        if (client < 0) {
            if (running_) continue;
            break;
        }
        std::thread([this, client] {
            handleClient(client);
            ::close(client);
        }).detach();
    }
    return true;
}

void HttpServer::stop() {
    running_ = false;
    if (listenFd_ >= 0) {
        ::shutdown(listenFd_, SHUT_RDWR);
        ::close(listenFd_);
        listenFd_ = -1;
    }
}

void HttpServer::handleClient(int fd) {
    std::string raw;
    if (!readUntil(fd, raw, "\r\n\r\n")) return;
    size_t headerEnd = raw.find("\r\n\r\n");
    std::string head = raw.substr(0, headerEnd);
    std::string rest = raw.substr(headerEnd + 4);

    // Request line: METHOD SP TARGET SP VERSION
    size_t lineEnd = head.find("\r\n");
    std::string requestLine = head.substr(0, lineEnd);
    size_t sp1 = requestLine.find(' ');
    size_t sp2 = requestLine.find(' ', sp1 + 1);
    if (sp1 == std::string::npos || sp2 == std::string::npos) return;
    Request req;
    req.method = requestLine.substr(0, sp1);
    std::string target = requestLine.substr(sp1 + 1, sp2 - sp1 - 1);

    // Headers
    size_t pos = lineEnd + 2;
    size_t contentLength = 0;
    while (pos < head.size()) {
        size_t eol = head.find("\r\n", pos);
        if (eol == std::string::npos) eol = head.size();
        std::string line = head.substr(pos, eol - pos);
        size_t colon = line.find(':');
        if (colon != std::string::npos) {
            std::string name = toLower(line.substr(0, colon));
            std::string value = line.substr(colon + 1);
            size_t first = value.find_first_not_of(" \t");
            if (first != std::string::npos) value = value.substr(first);
            req.headers[name] = value;
            if (name == "content-length") {
                try {
                    contentLength = static_cast<size_t>(std::stoul(value));
                } catch (...) {
                    contentLength = 0;
                }
            }
        }
        pos = eol + 2;
    }

    // Path + query
    size_t q = target.find('?');
    req.path = (q == std::string::npos) ? target : target.substr(0, q);
    if (q != std::string::npos) {
        std::string qs = target.substr(q + 1);
        size_t start = 0;
        while (start <= qs.size()) {
            size_t amp = qs.find('&', start);
            std::string pair = qs.substr(start, amp == std::string::npos
                                                    ? std::string::npos
                                                    : amp - start);
            size_t eq = pair.find('=');
            if (eq != std::string::npos)
                req.query[pair.substr(0, eq)] = pair.substr(eq + 1);
            else if (!pair.empty())
                req.query[pair] = "";
            if (amp == std::string::npos) break;
            start = amp + 1;
        }
    }

    // Body (may already be partly buffered)
    req.body = rest;
    while (req.body.size() < contentLength) {
        char chunk[4096];
        size_t want = std::min(sizeof chunk, contentLength - req.body.size());
        ssize_t n = ::recv(fd, chunk, want, 0);
        if (n <= 0) break;
        req.body.append(chunk, static_cast<size_t>(n));
    }
    if (req.body.size() > contentLength) req.body.resize(contentLength);

    Response resp;
    try {
        resp = router_.dispatch(req);
    } catch (const std::exception& e) {
        resp = Response::error(500, std::string("internal error: ") + e.what());
    }

    std::string out = "HTTP/1.1 " + std::to_string(resp.status) + " " +
                      reasonPhrase(resp.status) +
                      "\r\nContent-Type: application/json\r\nContent-Length: " +
                      std::to_string(resp.body.size()) +
                      "\r\nConnection: close\r\n\r\n" + resp.body;
    sendAll(fd, out);
}
