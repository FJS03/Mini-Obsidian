#pragma once
#include <string>

// Tiny JSON helpers for the HTTP API.
// Only handles what the web page sends: one flat object with string values.

inline std::string jsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:   out += c;
        }
    }
    return out;
}

// Turns "\n" back into a real newline, \" into a quote, and so on.
// Returns false when the key is not in the body at all.
inline bool jsonStringField(const std::string& body, const std::string& key, std::string& out) {
    std::string needle = "\"" + key + "\"";
    size_t pos = body.find(needle);
    if (pos == std::string::npos) return false;
    pos = body.find(':', pos + needle.size());
    if (pos == std::string::npos) return false;
    pos = body.find('"', pos);
    if (pos == std::string::npos) return false;

    out.clear();
    for (size_t i = pos + 1; i < body.size(); ++i) {
        char c = body[i];
        if (c == '"') return true;
        if (c != '\\') {
            out += c;
            continue;
        }
        if (++i >= body.size()) break;
        switch (body[i]) {
            case 'n':  out += '\n'; break;
            case 't':  out += '\t'; break;
            case 'r':  out += '\r'; break;
            case 'b':  out += '\b'; break;
            case 'f':  out += '\f'; break;
            case '"':  out += '"';  break;
            case '\\': out += '\\'; break;
            case '/':  out += '/';  break;
            // shortcut: \uXXXX escapes are kept as typed; the web page only sends plain UTF-8.
            default:   out += '\\'; out += body[i]; break;
        }
    }
    return true;
}
