#pragma once
// Minimal JSON helpers for the API layer — no external library.
// jsonGetString / jsonGetInt extract a top-level field from a flat JSON
// object body; the router only needs simple request payloads.

#include <string>

namespace jsonutil {

// Escape for embedding inside a JSON string value.
inline std::string escape(const std::string& s) {
    std::string out;
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof buf, "\\u%04x", c);
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
        }
    }
    return out;
}

inline std::string str(const std::string& s) { return "\"" + escape(s) + "\""; }

// Find `"key":` in a flat JSON object and return the raw value span.
inline bool rawValue(const std::string& body, const std::string& key,
                     size_t& start, size_t& end) {
    std::string needle = "\"" + key + "\"";
    size_t pos = body.find(needle);
    if (pos == std::string::npos) return false;
    pos = body.find(':', pos + needle.size());
    if (pos == std::string::npos) return false;
    ++pos;
    while (pos < body.size() && (body[pos] == ' ' || body[pos] == '\t')) ++pos;
    start = pos;
    if (pos < body.size() && body[pos] == '"') {
        end = body.find('"', pos + 1);
        if (end == std::string::npos) return false;
        ++start;  // skip opening quote; end is the closing quote
        return true;
    }
    end = body.find_first_of(",}", pos);
    if (end == std::string::npos) return false;
    while (end > start && (body[end - 1] == ' ' || body[end - 1] == '\t')) --end;
    return true;
}

inline bool getString(const std::string& body, const std::string& key,
                      std::string& out) {
    size_t s, e;
    if (!rawValue(body, key, s, e)) return false;
    out = body.substr(s, e - s);
    return true;
}

inline bool getInt(const std::string& body, const std::string& key, int& out) {
    size_t s, e;
    if (!rawValue(body, key, s, e)) return false;
    try {
        out = std::stoi(body.substr(s, e - s));
    } catch (...) {
        return false;
    }
    return true;
}

inline bool getDouble(const std::string& body, const std::string& key,
                      double& out) {
    size_t s, e;
    if (!rawValue(body, key, s, e)) return false;
    try {
        out = std::stod(body.substr(s, e - s));
    } catch (...) {
        return false;
    }
    return true;
}

}  // namespace jsonutil
