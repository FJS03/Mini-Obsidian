#include "../include/DocxExport.h"
#include <cstdint>
#include <cctype>
#include <fstream>
#include <sstream>
#include <vector>
#include <utility>

namespace {

// Standard IEEE 802.3 CRC-32 for PKZIP entries.
uint32_t crc32Bytes(const std::string& data) {
    uint32_t crc = 0xFFFFFFFFu;
    for (unsigned char b : data) {
        crc ^= b;
        for (int i = 0; i < 8; ++i) {
            crc = (crc & 1u) ? ((crc >> 1) ^ 0xEDB88320u) : (crc >> 1);
        }
    }
    return crc ^ 0xFFFFFFFFu;
}

void writeU16(std::string& out, uint16_t v) {
    out.push_back((char)(v & 0xFF));
    out.push_back((char)((v >> 8) & 0xFF));
}

void writeU32(std::string& out, uint32_t v) {
    out.push_back((char)(v & 0xFF));
    out.push_back((char)((v >> 8) & 0xFF));
    out.push_back((char)((v >> 16) & 0xFF));
    out.push_back((char)((v >> 24) & 0xFF));
}

// Writes an uncompressed (STORED, method 0) ZIP archive with UTF-8 paths.
bool writeZipFile(const std::string& path,
                  const std::vector<std::pair<std::string, std::string>>& entries) {
    std::string archive;
    std::string centralDir;
    const uint16_t dosTime = 0x0000;
    const uint16_t dosDate = 0x5421;
    const uint16_t utf8Flag = 0x0800;

    for (const auto& entry : entries) {
        const std::string& name = entry.first;
        const std::string& data = entry.second;
        const uint32_t crc = crc32Bytes(data);
        const uint32_t size = (uint32_t)data.size();
        const uint32_t offset = (uint32_t)archive.size();
        const uint16_t nameLen = (uint16_t)name.size();

        // Local file header (30 bytes + filename + data)
        writeU32(archive, 0x04034B50u);
        writeU16(archive, 20);
        writeU16(archive, utf8Flag);
        writeU16(archive, 0); // STORED
        writeU16(archive, dosTime);
        writeU16(archive, dosDate);
        writeU32(archive, crc);
        writeU32(archive, size);
        writeU32(archive, size);
        writeU16(archive, nameLen);
        writeU16(archive, 0);
        archive += name;
        archive += data;

        // Central directory header (46 bytes + filename)
        writeU32(centralDir, 0x02014B50u);
        writeU16(centralDir, 20);
        writeU16(centralDir, 20);
        writeU16(centralDir, utf8Flag);
        writeU16(centralDir, 0);
        writeU16(centralDir, dosTime);
        writeU16(centralDir, dosDate);
        writeU32(centralDir, crc);
        writeU32(centralDir, size);
        writeU32(centralDir, size);
        writeU16(centralDir, nameLen);
        writeU16(centralDir, 0);
        writeU16(centralDir, 0);
        writeU16(centralDir, 0);
        writeU16(centralDir, 0);
        writeU32(centralDir, 0);
        writeU32(centralDir, offset);
        centralDir += name;
    }

    const uint32_t cdOffset = (uint32_t)archive.size();
    const uint32_t cdSize = (uint32_t)centralDir.size();
    archive += centralDir;

    // End of central directory (22 bytes)
    writeU32(archive, 0x06054B50u);
    writeU16(archive, 0);
    writeU16(archive, 0);
    writeU16(archive, (uint16_t)entries.size());
    writeU16(archive, (uint16_t)entries.size());
    writeU32(archive, cdSize);
    writeU32(archive, cdOffset);
    writeU16(archive, 0);

    std::ofstream out(path, std::ios::binary);
    if (!out.is_open()) return false;
    out.write(archive.data(), (std::streamsize)archive.size());
    out.close();
    return out.good();
}

std::string xmlEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        if (c < 0x20 && c != '\t') continue; // strip invalid XML 1.0 control bytes
        switch (c) {
            case '&':  out += "&amp;"; break;
            case '<':  out += "&lt;"; break;
            case '>':  out += "&gt;"; break;
            case '"':  out += "&quot;"; break;
            case '\'': out += "&apos;"; break;
            default:   out.push_back((char)c); break;
        }
    }
    return out;
}

std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

bool startsWith(const std::string& s, const std::string& p) {
    return s.size() >= p.size() && s.compare(0, p.size(), p) == 0;
}

std::string makeRun(const std::string& text, bool bold = false, bool italic = false,
                    bool code = false, bool strike = false, const std::string& color = "") {
    if (text.empty()) return "";
    std::string r = "<w:r>";
    if (bold || italic || code || strike || !color.empty()) {
        r += "<w:rPr>";
        if (code) r += "<w:rFonts w:ascii=\"Consolas\" w:hAnsi=\"Consolas\"/><w:sz w:val=\"20\"/><w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"F2F4F9\"/>";
        if (bold) r += "<w:b/>";
        if (italic) r += "<w:i/>";
        if (strike) r += "<w:strike/>";
        if (!color.empty()) r += "<w:color w:val=\"" + color + "\"/>";
        r += "</w:rPr>";
    }
    r += "<w:t xml:space=\"preserve\">" + xmlEscape(text) + "</w:t></w:r>";
    return r;
}

// Emits styled OOXML runs for inline Markdown (**bold**, *italic*, `code`, ~~strike~~, [[links]], [text](url)).
std::string inlineRuns(const std::string& text, bool forceBold = false,
                       bool forceItalic = false, const std::string& color = "") {
    std::string out;
    std::string buf;
    auto flush = [&]() {
        if (!buf.empty()) {
            out += makeRun(buf, forceBold, forceItalic, false, false, color);
            buf.clear();
        }
    };

    size_t i = 0;
    const size_t n = text.size();
    while (i < n) {
        if (text[i] == '`') {
            size_t end = text.find('`', i + 1);
            if (end != std::string::npos && end > i + 1) {
                flush();
                out += makeRun(text.substr(i + 1, end - i - 1), forceBold, forceItalic, true, false, color);
                i = end + 1;
                continue;
            }
        }
        if (i + 1 < n && text[i] == '*' && text[i + 1] == '*') {
            size_t end = text.find("**", i + 2);
            if (end != std::string::npos && end > i + 2) {
                flush();
                out += makeRun(text.substr(i + 2, end - i - 2), true, forceItalic, false, false, color);
                i = end + 2;
                continue;
            }
        }
        if (i + 1 < n && text[i] == '~' && text[i + 1] == '~') {
            size_t end = text.find("~~", i + 2);
            if (end != std::string::npos && end > i + 2) {
                flush();
                out += makeRun(text.substr(i + 2, end - i - 2), forceBold, forceItalic, false, true, color);
                i = end + 2;
                continue;
            }
        }
        if (text[i] == '*' && (i + 1 >= n || text[i + 1] != '*')) {
            size_t end = text.find('*', i + 1);
            if (end != std::string::npos && end > i + 1) {
                flush();
                out += makeRun(text.substr(i + 1, end - i - 1), forceBold, true, false, false, color);
                i = end + 1;
                continue;
            }
        }
        if (i + 1 < n && text[i] == '[' && text[i + 1] == '[') {
            size_t end = text.find("]]", i + 2);
            if (end != std::string::npos) {
                flush();
                std::string inner = text.substr(i + 2, end - i - 2);
                size_t bar = inner.find('|');
                std::string label = (bar != std::string::npos) ? inner.substr(bar + 1) : inner;
                out += makeRun(label, forceBold, forceItalic, false, false, "3455C9");
                i = end + 2;
                continue;
            }
        }
        if (text[i] == '[') {
            size_t closeBr = text.find(']', i + 1);
            if (closeBr != std::string::npos && closeBr + 1 < n && text[closeBr + 1] == '(') {
                size_t closePar = text.find(')', closeBr + 2);
                if (closePar != std::string::npos) {
                    flush();
                    std::string label = text.substr(i + 1, closeBr - i - 1);
                    std::string url = text.substr(closeBr + 2, closePar - closeBr - 2);
                    out += makeRun(label, forceBold, forceItalic, false, false, "3455C9");
                    if (!url.empty()) out += makeRun(" (" + url + ")", forceBold, forceItalic, false, false, "5B6480");
                    i = closePar + 1;
                    continue;
                }
            }
        }
        buf.push_back(text[i]);
        ++i;
    }
    flush();
    return out;
}

bool isTableRow(const std::string& line) {
    std::string t = trim(line);
    return t.size() >= 2 && t.front() == '|' && t.back() == '|';
}

bool isTableSeparator(const std::string& line) {
    std::string t = trim(line);
    if (!isTableRow(t)) return false;
    bool hasDash = false;
    for (char c : t) {
        if (c == '-') hasDash = true;
        else if (c != '|' && c != ':' && c != ' ' && c != '\t') return false;
    }
    return hasDash;
}

std::vector<std::string> splitTableCells(const std::string& line) {
    std::string t = trim(line);
    if (t.size() >= 2 && t.front() == '|' && t.back() == '|') {
        t = t.substr(1, t.size() - 2);
    }
    std::vector<std::string> cells;
    std::stringstream ss(t);
    std::string cell;
    while (std::getline(ss, cell, '|')) {
        cells.push_back(trim(cell));
    }
    return cells;
}

bool isHr(const std::string& line) {
    std::string s = trim(line);
    if (s.size() < 3) return false;
    char first = s[0];
    if (first != '-' && first != '*' && first != '_') return false;
    for (char c : s) if (c != first && c != ' ') return false;
    return true;
}

int headingLevel(const std::string& line) {
    size_t lvl = 0;
    while (lvl < line.size() && line[lvl] == '#' && lvl < 6) ++lvl;
    if (lvl > 0 && lvl < line.size() && line[lvl] == ' ') return (int)lvl;
    return 0;
}

std::string buildContentTypesXml() {
    return
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">\n"
        "  <Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>\n"
        "  <Default Extension=\"xml\" ContentType=\"application/xml\"/>\n"
        "  <Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>\n"
        "  <Override PartName=\"/word/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml\"/>\n"
        "</Types>\n";
}

std::string buildRootRelsXml() {
    return
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">\n"
        "  <Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>\n"
        "</Relationships>\n";
}

std::string buildDocumentRelsXml() {
    return
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">\n"
        "  <Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>\n"
        "</Relationships>\n";
}

std::string buildStylesXml() {
    return
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<w:styles xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">\n"
        "  <w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\">\n"
        "    <w:name w:val=\"Normal\"/>\n"
        "    <w:pPr><w:spacing w:after=\"120\" w:line=\"276\" w:lineRule=\"auto\"/></w:pPr>\n"
        "    <w:rPr><w:rFonts w:ascii=\"Calibri\" w:hAnsi=\"Calibri\"/><w:sz w:val=\"22\"/><w:color w:val=\"1B2130\"/></w:rPr>\n"
        "  </w:style>\n"
        "  <w:style w:type=\"paragraph\" w:styleId=\"Title\">\n"
        "    <w:name w:val=\"Title\"/>\n"
        "    <w:basedOn w:val=\"Normal\"/>\n"
        "    <w:pPr><w:spacing w:after=\"200\"/><w:pBdr><w:bottom w:val=\"single\" w:sz=\"6\" w:space=\"6\" w:color=\"CBD5E1\"/></w:pBdr></w:pPr>\n"
        "    <w:rPr><w:b/><w:sz w:val=\"44\"/><w:color w:val=\"0F172A\"/></w:rPr>\n"
        "  </w:style>\n"
        "  <w:style w:type=\"paragraph\" w:styleId=\"Heading1\">\n"
        "    <w:name w:val=\"heading 1\"/>\n"
        "    <w:basedOn w:val=\"Normal\"/>\n"
        "    <w:pPr><w:spacing w:before=\"240\" w:after=\"100\"/></w:pPr>\n"
        "    <w:rPr><w:b/><w:sz w:val=\"34\"/><w:color w:val=\"0F172A\"/></w:rPr>\n"
        "  </w:style>\n"
        "  <w:style w:type=\"paragraph\" w:styleId=\"Heading2\">\n"
        "    <w:name w:val=\"heading 2\"/>\n"
        "    <w:basedOn w:val=\"Normal\"/>\n"
        "    <w:pPr><w:spacing w:before=\"200\" w:after=\"80\"/></w:pPr>\n"
        "    <w:rPr><w:b/><w:sz w:val=\"28\"/><w:color w:val=\"1E293B\"/></w:rPr>\n"
        "  </w:style>\n"
        "  <w:style w:type=\"paragraph\" w:styleId=\"Heading3\">\n"
        "    <w:name w:val=\"heading 3\"/>\n"
        "    <w:basedOn w:val=\"Normal\"/>\n"
        "    <w:pPr><w:spacing w:before=\"160\" w:after=\"60\"/></w:pPr>\n"
        "    <w:rPr><w:b/><w:sz w:val=\"24\"/><w:color w:val=\"334155\"/></w:rPr>\n"
        "  </w:style>\n"
        "  <w:style w:type=\"paragraph\" w:styleId=\"Heading4\">\n"
        "    <w:name w:val=\"heading 4\"/>\n"
        "    <w:basedOn w:val=\"Normal\"/>\n"
        "    <w:pPr><w:spacing w:before=\"120\" w:after=\"40\"/></w:pPr>\n"
        "    <w:rPr><w:b/><w:sz w:val=\"22\"/><w:color w:val=\"475569\"/></w:rPr>\n"
        "  </w:style>\n"
        "</w:styles>\n";
}

std::string buildDocumentXml(const std::string& noteTitle, const std::string& markdownText) {
    std::vector<std::string> lines;
    {
        std::stringstream ss(markdownText);
        std::string line;
        while (std::getline(ss, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            lines.push_back(line);
        }
    }

    std::ostringstream body;
    if (!noteTitle.empty()) {
        body << "<w:p><w:pPr><w:pStyle w:val=\"Title\"/></w:pPr>"
             << makeRun(noteTitle) << "</w:p>\n";
    }

    bool inCode = false;
    std::vector<std::string> codeLines;
    auto flushCode = [&]() {
        if (codeLines.empty()) return;
        for (const auto& cl : codeLines) {
            body << "<w:p><w:pPr><w:ind w:left=\"240\"/><w:spacing w:after=\"40\"/><w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"F2F4F9\"/></w:pPr>"
                 << makeRun(cl.empty() ? " " : cl, false, false, true) << "</w:p>\n";
        }
        codeLines.clear();
    };

    for (size_t i = 0; i < lines.size(); ++i) {
        const std::string& line = lines[i];
        std::string t = trim(line);

        if (startsWith(t, "```")) {
            if (inCode) {
                flushCode();
                inCode = false;
            } else {
                inCode = true;
            }
            continue;
        }
        if (inCode) {
            codeLines.push_back(line);
            continue;
        }

        if (t.empty()) continue;

        // Tables (header + separator + body rows)
        if (i + 1 < lines.size() && isTableRow(line) && isTableSeparator(lines[i + 1])) {
            auto headers = splitTableCells(line);
            body << "<w:tbl><w:tblPr><w:tblBorders>"
                 << "<w:top w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"CBD5E1\"/>"
                 << "<w:left w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"CBD5E1\"/>"
                 << "<w:bottom w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"CBD5E1\"/>"
                 << "<w:right w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"CBD5E1\"/>"
                 << "<w:insideH w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"CBD5E1\"/>"
                 << "<w:insideV w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"CBD5E1\"/>"
                 << "</w:tblBorders></w:tblPr>\n<w:tblGrid>";
            const int colW = headers.empty() ? 9360 : (9360 / (int)headers.size());
            for (size_t c = 0; c < headers.size(); ++c) body << "<w:gridCol w:w=\"" << colW << "\"/>";
            body << "</w:tblGrid>\n";
            body << "<w:tr>";
            for (const auto& h : headers) {
                body << "<w:tc><w:tcPr><w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"F1F5F9\"/></w:tcPr>"
                     << "<w:p>" << inlineRuns(h, true) << "</w:p></w:tc>";
            }
            body << "</w:tr>\n";

            size_t j = i + 2;
            while (j < lines.size() && isTableRow(lines[j])) {
                auto row = splitTableCells(lines[j]);
                body << "<w:tr>";
                for (size_t c = 0; c < headers.size(); ++c) {
                    std::string cellText = c < row.size() ? row[c] : "";
                    body << "<w:tc><w:p>" << inlineRuns(cellText) << "</w:p></w:tc>";
                }
                body << "</w:tr>\n";
                ++j;
            }
            body << "</w:tbl>\n";
            i = j - 1;
            continue;
        }

        if (isHr(line)) {
            body << "<w:p><w:pPr><w:pBdr><w:bottom w:val=\"single\" w:sz=\"6\" w:space=\"1\" w:color=\"CBD5E1\"/></w:pBdr></w:pPr></w:p>\n";
            continue;
        }

        int lvl = headingLevel(line);
        if (lvl > 0) {
            std::string style = "Heading" + std::to_string(lvl > 4 ? 4 : lvl);
            body << "<w:p><w:pPr><w:pStyle w:val=\"" << style << "\"/></w:pPr>"
                 << inlineRuns(trim(line.substr((size_t)lvl + 1))) << "</w:p>\n";
            continue;
        }

        if (startsWith(t, ">")) {
            std::string qtext = trim(t.substr(1));
            body << "<w:p><w:pPr><w:ind w:left=\"360\"/><w:pBdr><w:left w:val=\"single\" w:sz=\"12\" w:space=\"8\" w:color=\"3455C9\"/></w:pBdr></w:pPr>"
                 << inlineRuns(qtext, false, true, "5B6480") << "</w:p>\n";
            continue;
        }

        bool bullet = startsWith(t, "- ") || startsWith(t, "* ") || startsWith(t, "+ ");
        if (bullet) {
            std::string item = t.substr(2);
            std::string prefix = "\xE2\x80\xA2 "; // UTF-8 bullet •
            if (item.size() >= 3 && item[0] == '[' && item[2] == ']' &&
                (item[1] == ' ' || item[1] == 'x' || item[1] == 'X')) {
                prefix = (item[1] == ' ') ? "\xE2\x98\x90 " : "\xE2\x98\x91 "; // ☐ / ☑
                item = trim(item.size() > 3 ? item.substr(3) : "");
            }
            body << "<w:p><w:pPr><w:ind w:left=\"360\" w:hanging=\"180\"/><w:spacing w:after=\"60\"/></w:pPr>"
                 << makeRun(prefix) << inlineRuns(item) << "</w:p>\n";
            continue;
        }

        size_t d = 0;
        while (d < t.size() && std::isdigit((unsigned char)t[d])) ++d;
        if (d > 0 && d + 1 < t.size() && (t[d] == '.' || t[d] == ')') && t[d + 1] == ' ') {
            std::string numPrefix = t.substr(0, d + 1) + " ";
            std::string item = trim(t.substr(d + 2));
            body << "<w:p><w:pPr><w:ind w:left=\"360\" w:hanging=\"220\"/><w:spacing w:after=\"60\"/></w:pPr>"
                 << makeRun(numPrefix) << inlineRuns(item) << "</w:p>\n";
            continue;
        }

        body << "<w:p>" << inlineRuns(t) << "</w:p>\n";
    }
    if (inCode) flushCode();

    return
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">\n"
        "  <w:body>\n" +
        body.str() +
        "    <w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\"/></w:sectPr>\n"
        "  </w:body>\n"
        "</w:document>\n";
}

} // namespace

bool DocxExport::exportNoteToDocx(const std::string& noteTitle,
                                  const std::string& markdownText,
                                  const std::string& outputDocxPath) {
    std::vector<std::pair<std::string, std::string>> entries = {
        {"[Content_Types].xml", buildContentTypesXml()},
        {"_rels/.rels", buildRootRelsXml()},
        {"word/_rels/document.xml.rels", buildDocumentRelsXml()},
        {"word/styles.xml", buildStylesXml()},
        {"word/document.xml", buildDocumentXml(noteTitle, markdownText)},
    };
    return writeZipFile(outputDocxPath, entries);
}
