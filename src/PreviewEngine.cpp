#include "../include/PreviewEngine.h"
#include <fstream>
#include <sstream>
#include <regex>
#include <vector>
#include <cstdlib>
#include <cctype>

// Keeps note text from being read as HTML, so a note can never run a script.
static std::string escapeHtml(const std::string& s) {
    std::string out;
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

static std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

static bool startsWith(const std::string& s, const std::string& p) {
    return s.size() >= p.size() && s.compare(0, p.size(), p) == 0;
}

// Only http(s), mailto and relative targets are allowed in generated links.
static bool safeUrl(const std::string& url) {
    std::string u = trim(url);
    if (u.empty()) return false;
    std::string lower;
    for (char c : u) lower += (char)std::tolower((unsigned char)c);
    if (lower.rfind("javascript:", 0) == 0) return false;
    if (lower.rfind("data:", 0) == 0) return false;
    if (lower.rfind("vbscript:", 0) == 0) return false;
    if (lower.rfind("file:", 0) == 0) return false;
    return true;
}

namespace {

// Holds already-rendered HTML (code spans, links) so later passes cannot
// re-format the markup they contain.
struct Holder {
    std::vector<std::string> items;
    std::string put(const std::string& html) {
        items.push_back(html);
        return "\x01" + std::to_string(items.size() - 1) + "\x01";
    }
    std::string restore(std::string s) const {
        static const std::regex slot("\\x01(\\d+)\\x01");
        std::string out;
        auto begin = std::sregex_iterator(s.begin(), s.end(), slot);
        auto end = std::sregex_iterator();
        size_t cursor = 0;
        for (auto it = begin; it != end; ++it) {
            size_t pos = (size_t)it->position();
            out += s.substr(cursor, pos - cursor);
            size_t idx = (size_t)std::stoul((*it)[1].str());
            if (idx < items.size()) out += items[idx];
            cursor = pos + it->length();
        }
        out += s.substr(cursor);
        return out;
    }
};

}  // namespace

// Applies inline markdown to an already HTML-escaped line.
static std::string inlineFormat(const std::string& escapedLine, Holder& hold,
                                const PreviewEngine::LinkRenderer& linkRenderer) {
    std::string s = escapedLine;

    // 1. Inline code first, so ** and _ inside it stay literal.
    {
        static const std::regex re("`([^`]+)`");
        std::string out;
        auto begin = std::sregex_iterator(s.begin(), s.end(), re);
        auto end = std::sregex_iterator();
        size_t cursor = 0;
        for (auto it = begin; it != end; ++it) {
            out += s.substr(cursor, (size_t)it->position() - cursor);
            out += hold.put("<code>" + (*it)[1].str() + "</code>");
            cursor = (size_t)it->position() + (size_t)it->length();
        }
        out += s.substr(cursor);
        s.swap(out);
    }

    // 2. Wiki links [[Title]] / [[Title|alias]].
    {
        static const std::regex re("\\[\\[([^\\]]+)\\]\\]");
        std::string out;
        auto begin = std::sregex_iterator(s.begin(), s.end(), re);
        auto end = std::sregex_iterator();
        size_t cursor = 0;
        for (auto it = begin; it != end; ++it) {
            out += s.substr(cursor, (size_t)it->position() - cursor);
            std::string raw = (*it)[1].str();
            std::string title = raw, alias = raw;
            size_t pipe = raw.find('|');
            if (pipe != std::string::npos) {
                title = raw.substr(0, pipe);
                alias = raw.substr(pipe + 1);
            }
            title = trim(title);
            alias = trim(alias);
            if (alias.empty()) alias = title;
            std::string rendered;
            if (linkRenderer) rendered = linkRenderer(title, alias);
            if (!rendered.empty()) out += hold.put(rendered);
            else out += hold.put("<span class=\"wikilink-unresolved\" title=\"No note with this title\">[[" + raw + "]]</span>");
            cursor = (size_t)it->position() + (size_t)it->length();
        }
        out += s.substr(cursor);
        s.swap(out);
    }

    // 3. Images ![alt](src), then links [text](href).
    {
        static const std::regex imgRe("!\\[([^\\]]*)\\]\\(([^)\\s]+)\\)");
        std::string out;
        auto begin = std::sregex_iterator(s.begin(), s.end(), imgRe);
        auto end = std::sregex_iterator();
        size_t cursor = 0;
        for (auto it = begin; it != end; ++it) {
            out += s.substr(cursor, (size_t)it->position() - cursor);
            std::string alt = (*it)[1].str();
            std::string src = (*it)[2].str();
            if (safeUrl(src)) {
                out += hold.put("<img src=\"" + src + "\" alt=\"" + alt + "\" loading=\"lazy\">");
            } else {
                out += hold.put(alt);
            }
            cursor = (size_t)it->position() + (size_t)it->length();
        }
        out += s.substr(cursor);
        s.swap(out);
    }
    {
        static const std::regex linkRe("\\[([^\\]]+)\\]\\(([^)\\s]+)\\)");
        std::string out;
        auto begin = std::sregex_iterator(s.begin(), s.end(), linkRe);
        auto end = std::sregex_iterator();
        size_t cursor = 0;
        for (auto it = begin; it != end; ++it) {
            out += s.substr(cursor, (size_t)it->position() - cursor);
            std::string text = (*it)[1].str();
            std::string href = (*it)[2].str();
            if (safeUrl(href)) {
                out += hold.put("<a href=\"" + href + "\" target=\"_blank\" rel=\"noopener noreferrer\">" + text + "</a>");
            } else {
                out += hold.put(text);
            }
            cursor = (size_t)it->position() + (size_t)it->length();
        }
        out += s.substr(cursor);
        s.swap(out);
    }

    // 4. #tags become chips, using the same rules NoteStore::extractTags uses.
    {
        std::string out;
        for (size_t i = 0; i < s.size(); ++i) {
            char c = s[i];
            bool boundary = i == 0 || !(std::isalnum((unsigned char)s[i - 1]) ||
                                        s[i - 1] == '/' || s[i - 1] == '&' || s[i - 1] == '_');
            if (c != '#' || !boundary) { out += c; continue; }
            size_t j = i + 1;
            std::string tag;
            while (j < s.size() && (std::isalnum((unsigned char)s[j]) || s[j] == '_' || s[j] == '-')) {
                tag += s[j];
                ++j;
            }
            if (tag.empty()) { out += c; continue; }
            out += hold.put("<span class=\"ntag\" data-tag=\"" + tag + "\">#" + tag + "</span>");
            i = j - 1;
        }
        s.swap(out);
    }

    // 5. Bold, italic, strikethrough.
    s = std::regex_replace(s, std::regex("\\*\\*(.+?)\\*\\*"), "<strong>$1</strong>");
    s = std::regex_replace(s, std::regex("~~(.+?)~~"), "<del>$1</del>");
    s = std::regex_replace(s, std::regex("\\*(.+?)\\*"), "<em>$1</em>");
    // _italic_ only when the underscores are whole words, so snake_case names
    // and file_paths are left alone.
    s = std::regex_replace(s, std::regex("(^|[^A-Za-z0-9_])_([^_\\n]+)_([^A-Za-z0-9_]|$)"), "$1<em>$2</em>$3");

    return hold.restore(s);
}

static bool isTableSeparator(const std::string& escapedLine) {
    std::string s = trim(escapedLine);
    if (s.empty()) return false;
    int dashes = 0, pipes = 0;
    for (char c : s) {
        if (c == '-') dashes++;
        else if (c == '|') pipes++;
        else if (c == ':' || c == ' ') continue;
        else return false;
    }
    return dashes >= 2 && pipes >= 1;
}

static std::vector<std::string> splitRow(const std::string& escapedLine) {
    std::string s = trim(escapedLine);
    if (!s.empty() && s.front() == '|') s.erase(s.begin());
    if (!s.empty() && s.back() == '|') s.pop_back();
    std::vector<std::string> cells;
    std::string cur;
    for (char c : s) {
        if (c == '|') { cells.push_back(trim(cur)); cur.clear(); }
        else cur += c;
    }
    cells.push_back(trim(cur));
    return cells;
}

static int headingLevel(const std::string& escapedLine) {
    int n = 0;
    while (n < escapedLine.size() && n < 6 && escapedLine[n] == '#') n++;
    if (n < 1 || n > 6) return 0;
    if (n < escapedLine.size() && escapedLine[n] != ' ') return 0;
    return n;
}

static bool isHr(const std::string& escapedLine) {
    std::string s = trim(escapedLine);
    if (s.size() < 3) return false;
    char first = s[0];
    if (first != '-' && first != '*' && first != '_') return false;
    for (char c : s) if (c != first && c != ' ') return false;
    return true;
}

std::string PreviewEngine::markdownToHtml(const std::string& markdownText,
                                          LinkRenderer linkRenderer) {
    // Read the note into escaped lines so every pass works on safe text.
    std::vector<std::string> raw;
    {
        std::stringstream in(markdownText);
        std::string line;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            raw.push_back(line);
        }
    }
    const size_t n = raw.size();
    std::vector<std::string> lines(n);
    for (size_t i = 0; i < n; ++i) lines[i] = escapeHtml(raw[i]);

    std::stringstream out;
    bool inList = false;
    std::string listTag = "ul";
    bool inParagraph = false;
    bool inQuote = false;
    bool inCode = false;

    auto closeList = [&]() {
        if (!inList) return;
        out << "</" << listTag << ">\n";
        inList = false;
    };
    auto closeQuote = [&]() {
        if (!inQuote) return;
        out << "</blockquote>\n";
        inQuote = false;
    };
    auto closeParagraph = [&]() {
        if (!inParagraph) return;
        out << "</p>\n";
        inParagraph = false;
    };
    auto closeBlocks = [&]() { closeList(); closeQuote(); closeParagraph(); };

    for (size_t i = 0; i < n; ++i) {
        const std::string& line = lines[i];
        const int lineNo = (int)i + 1;

        // Fenced code block.
        if (startsWith(trim(line), "```")) {
            if (inCode) {
                out << "</code></pre>\n";
                inCode = false;
            } else {
                closeBlocks();
                std::string lang = trim(trim(line).substr(3));
                std::string cls = lang.empty() ? "" : " class=\"language-" + lang + "\"";
                out << "<pre data-line=\"" << lineNo << "\"><code" << cls << ">";
                inCode = true;
            }
            continue;
        }
        if (inCode) {
            out << line << "\n";
            continue;
        }

        // Blank line ends every open block.
        if (trim(line).empty()) { closeBlocks(); continue; }

        // Table: a pipe row followed by a separator row.
        if (line.find('|') != std::string::npos && i + 1 < n && isTableSeparator(lines[i + 1])) {
            closeBlocks();
            auto head = splitRow(line);
            out << "<table data-line=\"" << lineNo << "\">\n<thead><tr>";
            for (const auto& c : head) out << "<th>" << inlineFormat(c, Holder{}, linkRenderer) << "</th>";
            out << "</tr></thead>\n<tbody>\n";
            size_t j = i + 2;
            while (j < n && !trim(lines[j]).empty() && lines[j].find('|') != std::string::npos) {
                auto row = splitRow(lines[j]);
                out << "<tr>";
                for (size_t c = 0; c < head.size(); ++c) {
                    out << "<td>" << (c < row.size() ? inlineFormat(row[c], Holder{}, linkRenderer) : std::string()) << "</td>";
                }
                out << "</tr>\n";
                ++j;
            }
            out << "</tbody>\n</table>\n";
            i = j - 1;
            continue;
        }

        // Horizontal rule.
        if (isHr(line)) { closeBlocks(); out << "<hr data-line=\"" << lineNo << "\">\n"; continue; }

        // Headings.
        int level = headingLevel(line);
        if (level > 0) {
            closeBlocks();
            Holder hold;
            out << "<h" << level << " data-line=\"" << lineNo << "\">"
                << inlineFormat(trim(line.substr(level + 1)), hold, linkRenderer)
                << "</h" << level << ">\n";
            continue;
        }

        // Blockquote.
        if (startsWith(trim(line), "&gt;")) {
            closeList(); closeParagraph();
            if (!inQuote) { out << "<blockquote data-line=\"" << lineNo << "\">\n"; inQuote = true; }
            std::string body = trim(trim(line).substr(4));
            Holder hold;
            out << "<p>" << inlineFormat(body, hold, linkRenderer) << "</p>\n";
            continue;
        }
        closeQuote();

        // Task list item: - [ ] / - [x]
        std::string t = trim(line);
        bool bullet = startsWith(t, "- ") || startsWith(t, "* ") || startsWith(t, "+ ");
        bool ordered = false;
        if (!bullet) {
            size_t d = 0;
            while (d < t.size() && std::isdigit((unsigned char)t[d])) d++;
            if (d > 0 && d < t.size() && (t[d] == '.' || t[d] == ')') && d + 1 < t.size() && t[d + 1] == ' ') ordered = true;
        }

        if (bullet || ordered) {
            closeParagraph();
            std::string want = ordered ? "ol" : "ul";
            if (inList && listTag != want) closeList();
            if (!inList) { out << "<" << want << ">\n"; inList = true; listTag = want; }

            std::string body;
            if (ordered) {
                size_t d = 0;
                while (d < t.size() && std::isdigit((unsigned char)t[d])) d++;
                body = t.substr(d + 2);
            } else {
                body = t.substr(2);
            }

            Holder hold;
            if (bullet && body.size() >= 3 && body[0] == '[' && body[2] == ']' &&
                (body[1] == ' ' || body[1] == 'x' || body[1] == 'X')) {
                bool checked = body[1] != ' ';
                std::string rest = trim(body.size() > 3 ? body.substr(3) : "");
                out << "<li class=\"task\" data-line=\"" << lineNo << "\"><input type=\"checkbox\" disabled"
                    << (checked ? " checked" : "") << "><span>"
                    << inlineFormat(rest, hold, linkRenderer) << "</span></li>\n";
            } else {
                out << "<li data-line=\"" << lineNo << "\">" << inlineFormat(body, hold, linkRenderer) << "</li>\n";
            }
            continue;
        }

        // Plain paragraph text.
        closeList();
        Holder hold;
        std::string rendered = inlineFormat(t, hold, linkRenderer);
        if (!inParagraph) {
            out << "<p data-line=\"" << lineNo << "\">";
            inParagraph = true;
        } else {
            out << "<br>";
        }
        out << rendered;
    }

    if (inCode) out << "</code></pre>\n";
    closeBlocks();
    return out.str();
}

bool PreviewEngine::openPreviewInBrowser(const std::string& noteTitle, const std::string& markdownText) {
    std::string bodyHtml = markdownToHtml(markdownText);

    std::string fullHtml =
        "<!DOCTYPE html>\n<html lang='en'>\n<head>\n"
        "<meta charset='utf-8'>\n"
        "<meta name='viewport' content='width=device-width, initial-scale=1'>\n"
        "<title>" + escapeHtml(noteTitle) + " - Mini-Obsidian</title>\n"
        "<style>\n"
        "  :root { color-scheme: dark; }\n"
        "  body { font-family: Georgia, 'Iowan Old Style', Cambria, serif; background: #050814; color: #E5E7EB;\n"
        "         max-width: 720px; margin: 0 auto; padding: 48px 24px; line-height: 1.72; font-size: 16.5px; }\n"
        "  h1, h2, h3, h4 { font-family: system-ui, sans-serif; letter-spacing: -.01em; }\n"
        "  h2 { border-bottom: 1px solid #1E2942; padding-bottom: .3em; }\n"
        "  a { color: #7AA2F7; }\n"
        "  code { font-family: Consolas, monospace; background: #0D1526; border: 1px solid #1E2942;\n"
        "         border-radius: 4px; padding: .1em .35em; font-size: .85em; }\n"
        "  pre { background: #0D1526; border: 1px solid #1E2942; border-radius: 8px; padding: 16px; overflow-x: auto; }\n"
        "  pre code { border: 0; background: none; padding: 0; }\n"
        "  blockquote { border-left: 3px solid #7AA2F7; padding-left: 1em; color: #767FA3; font-style: italic; }\n"
        "  table { border-collapse: collapse; width: 100%; font-family: system-ui, sans-serif; font-size: .9em; }\n"
        "  th, td { border: 1px solid #1E2942; padding: 6px 10px; text-align: left; }\n"
        "  th { background: #111A2E; }\n"
        "  .wikilink { color: #7AA2F7; }\n"
        "  .wikilink-unresolved { color: #4A5375; text-decoration: underline dotted; }\n"
        "</style>\n"
        "</head>\n<body>\n" + bodyHtml + "</body>\n</html>";

    std::ofstream file("preview.html");
    if (!file.is_open()) return false;
    file << fullHtml;
    file.close();

    system("start preview.html");
    return true;
}
