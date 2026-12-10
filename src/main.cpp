// Smart Library Management System — entry point.
// Loads CSV data, then serves the REST API on a raw-socket HTTP server.
//
// Usage:
//   smart-library [--port 8080] [--data data]
//   smart-library --help

#include <iostream>
#include <string>

#include "api/http_server.h"
#include "api/router.h"
#include "backend/library_service.h"

namespace {

void printHelp(const char* prog) {
    std::cout << "Smart Library Management System\n\n"
              << "Usage: " << prog << " [--port N] [--data DIR]\n\n"
              << "  --port N    HTTP port (default 8080)\n"
              << "  --data DIR  CSV data directory (default data)\n"
              << "  --help      Show this help\n";
}

}  // namespace

int main(int argc, char** argv) {
    int port = 8080;
    std::string dataDir = "data";
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            printHelp(argv[0]);
            return 0;
        }
        if (arg == "--port" && i + 1 < argc) port = std::stoi(argv[++i]);
        else if (arg == "--data" && i + 1 < argc) dataDir = argv[++i];
        else if (arg.rfind("--port=", 0) == 0) port = std::stoi(arg.substr(7));
        else if (arg.rfind("--data=", 0) == 0) dataDir = arg.substr(7);
        else {
            std::cerr << "Unknown argument: " << arg << "\n";
            printHelp(argv[0]);
            return 1;
        }
    }

    LibraryService service(dataDir);
    service.load();
    LibraryStats s = service.stats();
    std::cout << "Loaded " << s.totalBooks << " books (" << s.totalCopies
              << " copies), " << s.totalMembers << " members, " << s.activeLoans
              << " active loans from " << dataDir << "/\n";

    Router router(service);
    std::cout << "Registered " << router.routeCount() << " API endpoints\n";
    HttpServer server(port, router);
    if (!server.start()) {
        std::cerr << "Failed to bind port " << port << "\n";
        return 1;
    }
    return 0;
}
