#include "../include/PreviewEngine.h"
#include <fstream>
#include <sstream>
#include <regex>
#include <cstdlib>

// Keeps note text from being read as HTML, so a note can never run a script.
static std::string escapeHtml(const std::string& s) {    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        switch (c) {
            case '&':  out += "&amp;"; break;
            case '<':  out += "&lt;"; break;
            case '>':  out += "&gt;"; break;
            case '"':  out += "&quot;"; break;
            default:   out += c;
        }
    }
    return out;
}

// Bold and italic work in paragraphs and inside bullet points alike.
static std::string inlineFormat(const std::string& escapedLine) {
    std::string s = std::regex_replace(escapedLine, std::regex("\\*\\*(.*?)\\*\\*"), "<strong>$1</strong>");
    return std::regex_replace(s, std::regex("\\*(.*?)\\*"), "<em>$1</em>");
}

std::string PreviewEngine::markdownToHtml(const std::string& markdownText,
                                         LinkRenderer linkRenderer) {
    std::stringstream in(markdownText);
    std::stringstream out;
    std::string line;
    bool inList = false;

    while (std::getline(in, line)) {
        line = escapeHtml(line);
        // Render wiki-style [[Title]] links (after HTML escaping, so titles are safe).
        {
            std::regex wlRe("\\[\\[([^\\]]+)\\]\\]");
            std::smatch wlMatch;
            std::string result;
            std::string remaining = line;
            while (std::regex_search(remaining, wlMatch, wlRe)) {
                result += wlMatch.prefix().str();
                std::string raw = wlMatch[1].str();
                // Support alias syntax: [[Title|alias]]
                std::string title = raw;
                std::string alias = raw;
                size_t pipe = raw.find('|');
                if (pipe != std::string::npos) {
                    title = raw.substr(0, pipe);
                    alias = raw.substr(pipe + 1);
                }
                // Trim whitespace.
                auto trim = [](std::string& s) {
                    size_t a = s.find_first_not_of(" \t");
                    if (a == std::string::npos) { s.clear(); return; }
                    size_t b = s.find_last_not_of(" \t");
                    s = s.substr(a, b - a + 1);
                };
                trim(title);
                trim(alias);
                if (alias.empty()) alias = title;
                std::string rendered;
                if (linkRenderer) rendered = linkRenderer(title, alias);
                if (!rendered.empty()) {
                    result += rendered;
                } else {
                    result += "<span class=\"wikilink-unresolved\">[[";
                    result += raw;
                    result += "]]</span>";
                }
                remaining = wlMatch.suffix().str();
            }
            result += remaining;
            line = result;
        }
        if (line.empty()) {
            if (inList) {
                out << "</ul>\n";
                inList = false;
            }
            continue;
        }

        // 1. Headings (# Heading, ## Heading)
        if (line.rfind("### ", 0) == 0) {
            out << "<h3>" << line.substr(4) << "</h3>\n";
            continue;
        }
        if (line.rfind("## ", 0) == 0) {
            out << "<h2>" << line.substr(3) << "</h2>\n";
            continue;
        }
        if (line.rfind("# ", 0) == 0) {
            out << "<h1>" << line.substr(2) << "</h1>\n";
            continue;
        }

        // 2. Unordered lists (- Item or * Item)
        if (line.rfind("- ", 0) == 0 || line.rfind("* ", 0) == 0) {
            if (!inList) {
                out << "<ul>\n";
                inList = true;
            }
            out << "  <li>" << inlineFormat(line.substr(2)) << "</li>\n";
            continue;
        } else if (inList) {
            out << "</ul>\n";
            inList = false;
        }

        // 3. Inline Bold (**text**) and Italic (*text*)
        std::string parsedLine = inlineFormat(line);

        // 4. Regular paragraph
        out << "<p>" << parsedLine << "</p>\n";
    }

    if (inList) {
        out << "</ul>\n";
    }

    return out.str();
}

bool PreviewEngine::openPreviewInBrowser(const std::string& noteTitle, const std::string& markdownText) {
    std::string bodyHtml = markdownToHtml(markdownText);

    // Wrap in a sleek, modern Obsidian-style dark theme template
    std::string fullHtml = 
        "<!DOCTYPE html>\n<html>\n<head>\n"
        "<meta charset='utf-8'>\n"
        "<title>" + escapeHtml(noteTitle) + " - Preview</title>\n"
        "<style>\n"
        "  body { font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, Helvetica, Arial, sans-serif; "
        "         background-color: #1e1e1e; color: #dcddde; max-width: 800px; margin: 40px auto; padding: 20px; line-height: 1.6; }\n"
        "  h1, h2, h3 { color: #8a63d2; border-bottom: 1px solid #333; padding-bottom: 8px; }\n"
        "  p { font-size: 16px; }\n"
        "  ul { padding-left: 25px; }\n"
        "  li { margin-bottom: 6px; }\n"
        "  strong { color: #e0af68; }\n"
        "  em { color: #7aa2f7; }\n"
        "</style>\n"
        "</head>\n<body>\n" + bodyHtml + "</body>\n</html>";

    std::ofstream file("preview.html");
    if (!file.is_open()) return false;
    file << fullHtml;
    file.close();

    // Open automatically in default browser (Windows)
    system("start preview.html");
    return true;
}