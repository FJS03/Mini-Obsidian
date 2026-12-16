#include "../include/Server.h"
#include "../include/NoteStore.h"
#include "../include/PreviewEngine.h"
#include "../include/PdfExport.h"
#include "../include/DocxExport.h"
#include "../include/PluginLoader.h"
#include "../include/SimpleJson.h"
#include <httplib.h>
#include <iostream>
#include <string>
#include <filesystem>
#include <sstream>
#include <fstream>
#include <thread>
#include <chrono>
#include <shellapi.h>

namespace fs = std::filesystem;

static std::string htmlEscape(const std::string& s) {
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

static std::string sanitizeExportName(const std::string& title) {
    std::string out = title;
    for (char& c : out) {
        if ((unsigned char)c < 32 || std::string("<>:\"/\\|?*").find(c) != std::string::npos) c = '_';
    }
    return out.empty() ? "note" : out;
}


void Server::run(int port) {
    httplib::Server svr;

    // The whole front end lives in web/ as real files, so the UI can be edited
    // without recompiling and the source never hits the compiler's string limit.
    if (fs::exists("web/index.html")) {
        svr.set_mount_point("/", "web");
    } else {
        std::cerr << "web/index.html is missing — run this from the project folder." << std::endl;
    }

    // Revalidate static files every load so UI edits show up without a hard refresh.
    svr.set_post_routing_handler([](const httplib::Request&, httplib::Response& res) {
        res.set_header("Cache-Control", "no-cache");
    });

    svr.Get("/api/health", [](const httplib::Request&, httplib::Response& res) {
        res.set_content("{\"status\":\"ok\"}", "application/json");
    });

    svr.Get("/api/notes", [](const httplib::Request&, httplib::Response& res) {
        auto notes = NoteStore::listAllNotes();
        std::string json = "[";
        for (size_t i = 0; i < notes.size(); ++i) {
            auto tags = NoteStore::extractTags(notes[i].content);
            if (i) json += ",";
            json += "{\"id\":" + std::to_string(notes[i].id) +
                    ",\"title\":\"" + jsonEscape(notes[i].title) + "\"" +
                    ",\"filePath\":\"" + jsonEscape(notes[i].filePath) + "\"" +
                    ",\"createdAt\":\"" + jsonEscape(notes[i].createdAt) + "\"" +
                    ",\"tags\":[";
            for (size_t t = 0; t < tags.size(); ++t) {
                if (t) json += ",";
                json += "\"" + jsonEscape(tags[t]) + "\"";
            }
            json += "]}";
        }
        json += "]";
        res.set_content(json, "application/json");
    });

    svr.Get(R"(/api/notes/(\d+))", [](const httplib::Request& req, httplib::Response& res) {
        int id = std::stoi(req.matches[1].str());
        Note n = NoteStore::getNote(id);
        if (n.id == -1) { res.status = 404; res.set_content("{\"error\":\"not found\"}", "application/json"); return; }
        std::string json = "{\"id\":" + std::to_string(n.id) +
            ",\"title\":\"" + jsonEscape(n.title) + "\"" +
            ",\"content\":\"" + jsonEscape(n.content) + "\"" +
            ",\"filePath\":\"" + jsonEscape(n.filePath) + "\"" +
            ",\"createdAt\":\"" + jsonEscape(n.createdAt) + "\"}";
        res.set_content(json, "application/json");
    });

    svr.Get(R"(/api/preview/(\d+))", [](const httplib::Request& req, httplib::Response& res) {
        int id = std::stoi(req.matches[1].str());
        Note n = NoteStore::getNote(id);
        if (n.id == -1) { res.status = 404; res.set_content("not found", "text/plain"); return; }
        auto renderer = [](const std::string& title, const std::string& alias) -> std::string {
            int tid = NoteStore::getNoteIdByTitle(title);
            if (tid < 1) return "";
            return "<a class=\"wikilink\" data-id=\"" + std::to_string(tid) + "\">" + htmlEscape(alias) + "</a>";
        };
        res.set_content(PreviewEngine::markdownToHtml(n.content, renderer), "text/html");
    });

    svr.Post("/api/preview", [](const httplib::Request& req, httplib::Response& res) {
        std::string content;
        jsonStringField(req.body, "content", content);
        auto renderer = [](const std::string& title, const std::string& alias) -> std::string {
            int tid = NoteStore::getNoteIdByTitle(title);
            if (tid < 1) return "";
            return "<a class=\"wikilink\" data-id=\"" + std::to_string(tid) + "\">" + htmlEscape(alias) + "</a>";
        };
        res.set_content(PreviewEngine::markdownToHtml(content, renderer), "text/html");
    });

    svr.Post("/api/notes", [](const httplib::Request& req, httplib::Response& res) {
        std::string title, content;
        jsonStringField(req.body, "title", title);
        jsonStringField(req.body, "content", content);
        if (title.empty()) { res.status = 400; res.set_content("{\"error\":\"title required\"}", "application/json"); return; }
        int id = NoteStore::createNote(title, content);
        if (id <= 0) { res.status = 500; res.set_content("{\"error\":\"could not save note\"}", "application/json"); return; }
        res.set_content("{\"id\":" + std::to_string(id) + "}", "application/json");
    });

    svr.Put(R"(/api/notes/(\d+))", [](const httplib::Request& req, httplib::Response& res) {
        int id = std::stoi(req.matches[1].str());
        std::string title, content;
        bool hasTitle = jsonStringField(req.body, "title", title);
        bool hasContent = jsonStringField(req.body, "content", content);
        Note cur = NoteStore::getNote(id);
        if (cur.id == -1) { res.status = 404; res.set_content("{\"error\":\"not found\"}", "application/json"); return; }
        // Empty content is a real edit (user cleared the note), so only fall back when the field is missing.
        if (!hasTitle || title.empty()) title = cur.title;
        if (!hasContent) content = cur.content;
        if (NoteStore::updateNote(id, title, content)) {
            res.set_content("{\"ok\":true}", "application/json");
        } else {
            res.status = 400;
            res.set_content("{\"error\":\"update failed\"}", "application/json");
        }
    });

    svr.Post(R"(/api/notes/(\d+)/move)", [](const httplib::Request& req, httplib::Response& res) {
        int id = std::stoi(req.matches[1].str());
        std::string folder;
        if (!jsonStringField(req.body, "folder", folder)) {
            res.status = 400;
            res.set_content("{\"error\":\"folder required\"}", "application/json");
            return;
        }
        if (NoteStore::moveNoteToFolder(id, folder)) {
            res.set_content("{\"ok\":true}", "application/json");
        } else {
            res.status = 500;
            res.set_content("{\"error\":\"move failed\"}", "application/json");
        }
    });
     
    svr.Delete(R"(/api/notes/(\d+))", [](const httplib::Request& req, httplib::Response& res) {
        int id = std::stoi(req.matches[1].str());
        if (NoteStore::deleteNote(id)) {
            res.set_content("{\"ok\":true}", "application/json");
        } else {
            res.status = 404;
            res.set_content("{\"error\":\"not found\"}", "application/json");
        }
    });

    svr.Get("/api/search", [](const httplib::Request& req, httplib::Response& res) {
        std::string q = req.get_param_value("q");
        auto results = NoteStore::searchNotes(q);
        std::string json = "[";
        for (size_t i = 0; i < results.size(); ++i) {
            if (i) json += ",";
            json += "{\"id\":" + std::to_string(results[i].id) +
                    ",\"title\":\"" + jsonEscape(results[i].title) + "\"}";
        }
        json += "]";
        res.set_content(json, "application/json");
    });

    // Notes this note links to (outgoing).
    svr.Get(R"(/api/notes/(\d+)/links)", [](const httplib::Request& req, httplib::Response& res) {
        int id = std::stoi(req.matches[1].str());
        auto results = NoteStore::getLinksFrom(id);
        std::string json = "[";
        for (size_t i = 0; i < results.size(); ++i) {
            if (i) json += ",";
            json += "{\"id\":" + std::to_string(results[i].id) +
                    ",\"title\":\"" + jsonEscape(results[i].title) + "\"}";
        }
        json += "]";
        res.set_content(json, "application/json");
    });

    // Notes that link to this note (backlinks).
    svr.Get(R"(/api/notes/(\d+)/backlinks)", [](const httplib::Request& req, httplib::Response& res) {
        int id = std::stoi(req.matches[1].str());
        auto results = NoteStore::getLinksTo(id);
        std::string json = "[";
        for (size_t i = 0; i < results.size(); ++i) {
            if (i) json += ",";
            json += "{\"id\":" + std::to_string(results[i].id) +
                    ",\"title\":\"" + jsonEscape(results[i].title) + "\"}";
        }
        json += "]";
        res.set_content(json, "application/json");
    });

    // Full graph (nodes + edges) for the graph view.
    svr.Get("/api/graph", [](const httplib::Request&, httplib::Response& res) {
        auto notes = NoteStore::listAllNotes();
        auto links = NoteStore::getAllLinks();
        std::string json = "{\"nodes\":[";
        for (size_t i = 0; i < notes.size(); ++i) {
            if (i) json += ",";
            json += "{\"id\":" + std::to_string(notes[i].id) +
                    ",\"title\":\"" + jsonEscape(notes[i].title) + "\"}";
        }
        json += "],\"edges\":[";
        for (size_t i = 0; i < links.size(); ++i) {
            if (i) json += ",";
            json += "{\"from\":" + std::to_string(links[i].first) +
                    ",\"to\":" + std::to_string(links[i].second) + "}";
        }
        json += "]}";
        res.set_content(json, "application/json");
    });

    svr.Get(R"(/api/export/(\d+))", [](const httplib::Request& req, httplib::Response& res) {
        int id = std::stoi(req.matches[1].str());
        Note n = NoteStore::getNote(id);
        if (n.id == -1) { res.status = 404; res.set_content("{\"error\":\"not found\"}", "application/json"); return; }
        std::string pdfFilename = sanitizeExportName(n.title) + ".pdf";
        if (PdfExport::exportNoteToPdf(n.title, n.content, pdfFilename)) {
            res.set_content("{\"ok\":true,\"file\":\"" + jsonEscape(pdfFilename) + "\"}", "application/json");
        } else {
            res.status = 500;
            res.set_content("{\"error\":\"export failed\"}", "application/json");
        }
    });

    // Manual ZIP+OOXML DOCX export (no external dependencies).
    svr.Get(R"(/api/export/(\d+)/docx)", [](const httplib::Request& req, httplib::Response& res) {
        int id = std::stoi(req.matches[1].str());
        Note n = NoteStore::getNote(id);
        if (n.id == -1) { res.status = 404; res.set_content("{\"error\":\"not found\"}", "application/json"); return; }
        std::string docxFilename = sanitizeExportName(n.title) + ".docx";
        if (DocxExport::exportNoteToDocx(n.title, n.content, docxFilename)) {
            res.set_content("{\"ok\":true,\"file\":\"" + jsonEscape(docxFilename) + "\"}", "application/json");
        } else {
            res.status = 500;
            res.set_content("{\"error\":\"export failed\"}", "application/json");
        }
    });

    // Creates (or reopens) today's note under notes/Daily/.
    svr.Post("/api/daily", [](const httplib::Request&, httplib::Response& res) {
        int id = NoteStore::createDailyNote();
        if (id < 1) { res.status = 500; res.set_content("{\"error\":\"daily failed\"}", "application/json"); return; }
        Note n = NoteStore::getNote(id);
        res.set_content("{\"id\":" + std::to_string(id) +
                        ",\"title\":\"" + jsonEscape(n.title) + "\"}", "application/json");
    });

    // Templates are plain files in templates/*.md, so they can be edited in any editor.
    svr.Get("/api/templates", [](const httplib::Request&, httplib::Response& res) {
        std::string json = "[";
        bool first = true;
        std::error_code ec;
        if (fs::is_directory("templates", ec)) {
            for (const auto& e : fs::directory_iterator("templates", ec)) {
                if (!e.is_regular_file(ec) || e.path().extension() != ".md") continue;
                std::ifstream f(e.path(), std::ios::binary);
                std::ostringstream ss;
                ss << f.rdbuf();
                if (!first) json += ",";
                first = false;
                json += "{\"name\":\"" + jsonEscape(e.path().stem().string()) + "\"" +
                        ",\"content\":\"" + jsonEscape(ss.str()) + "\"}";
            }
        }
        json += "]";
        res.set_content(json, "application/json");
    });
     
    // List all folders (names under notes/, e.g. ["Daily", "Project"]).
    svr.Get("/api/folders", [](const httplib::Request&, httplib::Response& res) {
        std::vector<std::string> folders = NoteStore::listFolderNames();
        std::string json = "[";
        for (size_t i = 0; i < folders.size(); ++i) {
            if (i) json += ",";
            json += "\"" + jsonEscape(folders[i]) + "\"";
        }
        json += "]";
        res.set_content(json, "application/json");
    });
     
    // Create a new folder (notes/<folder>//)
    svr.Post("/api/folders", [](const httplib::Request& req, httplib::Response& res) {
        std::string folderName;
        if (!jsonStringField(req.body, "name", folderName)) {
            res.status = 400;
            res.set_content("{\"error\":\"folder name required\"}", "application/json");
            return;
        }
        if (folderName.empty()) {
            res.status = 400;
            res.set_content("{\"error\":\"folder name cannot be empty\"}", "application/json");
            return;
        }
        if (NoteStore::createFolder(folderName)) {
            res.set_content("{\"ok\":true}", "application/json");
        } else {
            res.status = 500;
            res.set_content("{\"error\":\"could not create folder\"}", "application/json");
        }
    });
     
    svr.Post("/api/folders/rename", [](const httplib::Request& req, httplib::Response& res) {
        std::string oldName, newName;
        if (!jsonStringField(req.body, "oldName", oldName) || !jsonStringField(req.body, "newName", newName)) {
            res.status = 400;
            res.set_content("{\"error\":\"oldName and newName required\"}", "application/json");
            return;
        }
        if (NoteStore::renameFolder(oldName, newName)) {
            res.set_content("{\"ok\":true}", "application/json");
        } else {
            res.status = 500;
            res.set_content("{\"error\":\"rename failed\"}", "application/json");
        }
    });
     
    svr.Post("/api/folders/delete", [](const httplib::Request& req, httplib::Response& res) {
        std::string name;
        if (!jsonStringField(req.body, "name", name)) {
            res.status = 400;
            res.set_content("{\"error\":\"name required\"}", "application/json");
            return;
        }
        if (NoteStore::deleteFolder(name)) {
            res.set_content("{\"ok\":true}", "application/json");
        } else {
            res.status = 500;
            res.set_content("{\"error\":\"delete failed (folder may not be empty)\"}", "application/json");
        }
    });
    
    // Standalone HTML export: one file, inline CSS, no script, no network.
    svr.Get(R"(/api/export/(\d+)/html)", [](const httplib::Request& req, httplib::Response& res) {
        int id = std::stoi(req.matches[1].str());
        Note n = NoteStore::getNote(id);
        if (n.id == -1) { res.status = 404; res.set_content("{\"error\":\"not found\"}", "application/json"); return; }

        auto renderer = [](const std::string& title, const std::string& alias) -> std::string {
            return "<span class=\"wikilink\">" + htmlEscape(alias) + "</span>";
        };
        std::string body = PreviewEngine::markdownToHtml(n.content, renderer);

        std::string doc =
            "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n"
            "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
            "<title>" + htmlEscape(n.title) + "</title>\n<style>\n"
            ":root{color-scheme:light dark}\n"
            "body{font-family:Georgia,'Iowan Old Style',Cambria,serif;max-width:720px;margin:0 auto;"
            "padding:48px 24px;line-height:1.72;font-size:17px;color:#1b2130;background:#fff}\n"
            "h1,h2,h3,h4,h5,h6{font-family:system-ui,-apple-system,'Segoe UI',sans-serif;letter-spacing:-.01em;line-height:1.25}\n"
            "h2{border-bottom:1px solid #e3e7ef;padding-bottom:.28em}\n"
            "a{color:#3455c9}\n"
            ".wikilink{color:#3455c9;border-bottom:1px solid currentColor}\n"
            ".wikilink-unresolved{color:#9aa1b5;border-bottom:1px dotted currentColor}\n"
            "code{font-family:Consolas,monospace;font-size:.85em;background:#f2f4f9;border:1px solid #e3e7ef;border-radius:4px;padding:.1em .35em}\n"
            "pre{background:#f2f4f9;border:1px solid #e3e7ef;border-radius:8px;padding:16px;overflow-x:auto}\n"
            "pre code{border:0;background:none;padding:0}\n"
            "blockquote{border-left:3px solid #3455c9;padding-left:1em;color:#5b6480;font-style:italic}\n"
            "table{border-collapse:collapse;width:100%;font-family:system-ui,sans-serif;font-size:.9em}\n"
            "th,td{border:1px solid #e3e7ef;padding:6px 10px;text-align:left}\n"
            "th{background:#f2f4f9}\n"
            "li.task{list-style:none;margin-left:-1.2em}\n"
            "img{max-width:100%;border-radius:8px}\n"
            "@media (prefers-color-scheme:dark){body{background:#0b1020;color:#e5e7eb}"
            "h2,blockquote,th,td,pre,code{border-color:#1e2942}th{background:#111a2e}"
            "pre,code{background:#0d1526}a,.wikilink{color:#7aa2f7}}\n"
            "@media print{body{max-width:none;padding:0}}\n"
            "</style>\n</head>\n<body>\n" + body + "\n</body>\n</html>\n";

        std::string filename = sanitizeExportName(n.title) + ".html";
        std::ofstream out(filename, std::ios::binary);
        if (!out) { res.status = 500; res.set_content("{\"error\":\"write failed\"}", "application/json"); return; }
        out << doc;
        out.close();
        res.set_content("{\"ok\":true,\"file\":\"" + jsonEscape(filename) + "\"}", "application/json");
    });

    svr.Get(R"(/download/(.+))", [](const httplib::Request& req, httplib::Response& res) {
        std::string name = req.matches[1].str();
        if (name.find("..") != std::string::npos || name.find('/') != std::string::npos || name.find('\\') != std::string::npos) {
            res.status = 400; res.set_content("bad filename", "text/plain"); return;
        }
        if (!fs::exists(name)) { res.status = 404; res.set_content("not found", "text/plain"); return; }
        std::ifstream f(name, std::ios::binary);
        std::ostringstream ss; ss << f.rdbuf();
        const bool isHtml = name.size() > 5 && name.compare(name.size() - 5, 5, ".html") == 0;
        const bool isDocx = name.size() > 5 && name.compare(name.size() - 5, 5, ".docx") == 0;
        const char* mime = isHtml ? "text/html"
            : (isDocx ? "application/vnd.openxmlformats-officedocument.wordprocessingml.document" : "application/pdf");
        res.set_content(ss.str(), mime);
        res.set_header("Content-Disposition", "attachment; filename=\"" + name + "\"");
    });

    svr.Get("/icon.svg", [](const httplib::Request&, httplib::Response& res) {
        std::ifstream f("docs/icon.svg", std::ios::binary);
        if (!f) { res.status = 404; res.set_content("no icon", "text/plain"); return; }
        std::ostringstream ss; ss << f.rdbuf();
        res.set_content(ss.str(), "image/svg+xml");
    });

    // Lists discovered plugins under plugins/<id>/plugin.json.
    svr.Get("/api/plugins", [](const httplib::Request&, httplib::Response& res) {
        auto list = PluginLoader::listPlugins();
        std::string json = "[";
        for (size_t i = 0; i < list.size(); ++i) {
            if (i) json += ",";
            json += "{\"id\":\"" + jsonEscape(list[i].id) + "\""
                    ",\"name\":\"" + jsonEscape(list[i].name) + "\""
                    ",\"version\":\"" + jsonEscape(list[i].version) + "\""
                    ",\"description\":\"" + jsonEscape(list[i].description) + "\"}";
        }
        json += "]";
        res.set_content(json, "application/json");
    });

    // Serves a validated plugin script for sandboxed browser execution.
    svr.Get(R"(/api/plugins/([A-Za-z0-9_-]+)/code)", [](const httplib::Request& req, httplib::Response& res) {
        std::string id = req.matches[1].str();
        std::string code;
        if (!PluginLoader::readPluginCode(id, code)) {
            res.status = 404;
            res.set_content("{\"error\":\"plugin not found\"}", "application/json");
            return;
        }
        res.set_content(code, "text/javascript; charset=utf-8");
    });

    std::cout << "Mini-Obsidian running at http://127.0.0.1:" << port << std::endl;
    std::thread([](int p) {
        std::this_thread::sleep_for(std::chrono::milliseconds(400));
        std::string url = "http://127.0.0.1:" + std::to_string(p);
        std::string appArg = "--app=" + url;
        HINSTANCE appRes = ShellExecuteA(NULL, "open", "msedge.exe", appArg.c_str(), NULL, SW_SHOWNORMAL);
        if ((INT_PTR)appRes <= 32) {
            appRes = ShellExecuteA(NULL, "open", "chrome.exe", appArg.c_str(), NULL, SW_SHOWNORMAL);
        }
        if ((INT_PTR)appRes <= 32) {
            ShellExecuteA(NULL, "open", url.c_str(), NULL, NULL, SW_SHOWNORMAL);
        }
    }, port).detach();
    svr.listen("127.0.0.1", port);
}
