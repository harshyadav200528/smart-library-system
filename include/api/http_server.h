#pragma once
// HttpServer — a minimal HTTP/1.1 server built on raw POSIX sockets.
// No web framework, zero dependencies. One thread per connection; the
// service itself is single-writer (requests are handled sequentially per
// connection, and the test workload is small).
// Supports: GET/POST/PUT/DELETE, headers, Content-Length bodies, keep-alive
// is NOT used (Connection: close).

#include <string>

#include "api/router.h"

class HttpServer {
public:
    HttpServer(int port, Router& router) : port_(port), router_(router) {}

    // Bind + listen and serve forever (until stop() is called or the
    // process exits). Returns false when the socket cannot be bound.
    bool start();
    void stop();

    int port() const { return port_; }

private:
    int port_;
    Router& router_;
    int listenFd_ = -1;
    bool running_ = false;

    void handleClient(int fd);
    static std::string readHttpRequest(int fd, std::string& outHeaders,
                                       std::string& outBody);
};
