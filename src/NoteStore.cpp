#include "../include/NoteStore.h"
#include "../include/FileIO.h"
#include "../include/sqlite3.h"
#include <iostream>
#include <ctime>
#include <algorithm>
#include <cstdio>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <regex>

static sqlite3* g_db = nullptr;

// FTS5 treats the query as syntax, so a stray quote or '+' makes it fail.
// Keep only letters, digits and spaces, then make the last word a prefix so
// "pointer" still finds "Pointers".
static std::string ftsQuery(const std::string& raw) {
    std::string safe;
    for (unsigned char c : raw) {
        if (std::isalnum(c) || c == ' ') safe += (char)c;
    }
    size_t end = safe.find_last_not_of(' ');
    if (end == std::string::npos) return "";
    safe.resize(end + 1);
    while (!safe.empty() && safe[0] == ' ') safe.erase(safe.begin());
    if (safe.empty()) return "";
    safe += '*';
    return safe;
}

static std::string getCurrentTime() {
    std::time_t now = std::time(nullptr);
    char buf[30];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", std::localtime(&now));
    return std::string(buf);
}

// Turns a note title into a file name Windows accepts, and keeps it short.
static std::string makeFileName(const std::string& title) {
    const std::string forbidden = "\\/:*?\"<>|";
    std::string name;
    for (unsigned char c : title) {
        if (c == ' ' || c == '\t' || forbidden.find((char)c) != std::string::npos) {
            name += '_';
        } else if (c >= 32) {
            name += (char)c;
        }
    }
    const size_t maxBytes = 80;
    if (name.size() > maxBytes) {
        size_t cut = maxBytes;
        while (cut > 0 && ((unsigned char)name[cut] & 0xC0) == 0x80) --cut;  // keep UTF-8 whole
        name.resize(cut);
    }
    if (name.empty()) name = "note";
    return name + ".md";
}

static bool filePathTaken(const std::string& filePath, int excludeId) {
    sqlite3_stmt* stmt = nullptr;
    bool taken = false;
    const char* sql = "SELECT 1 FROM notes WHERE filepath = ? AND id != ?;";
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, filePath.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 2, excludeId);
        taken = (sqlite3_step(stmt) == SQLITE_ROW);
        sqlite3_finalize(stmt);
    }
    return taken;
}

// Forward declaration.
static void refreshLinksForTitle(const std::string& title);

// Extracts the text inside [[...]] wiki links (e.g. "[[A]]" -> "A").
static std::vector<std::string> extractWikiLinkTitles(const std::string& content) {
    std::vector<std::string> titles;
    std::regex re("\\[\\[([^\\]]+)\\]\\]");
    std::smatch m;
    std::string s = content;
    while (std::regex_search(s, m, re)) {
        titles.push_back(m[1].str());
        s = m.suffix().str();
    }
    return titles;
}

// Two notes may share a title, so the second one gets "title-2.md".
static std::string uniqueFileName(const std::string& title, int excludeId) {
    std::string candidate = makeFileName(title);
    std::string stem = candidate.substr(0, candidate.size() - 3);
    for (int n = 2; filePathTaken(candidate, excludeId) && n < 1000; ++n) {
        candidate = stem + "-" + std::to_string(n) + ".md";
    }
    return candidate;
}

// Stores one note and its search index entry. Returns the new id.
static int insertNoteRow(const std::string& title, const std::string& content,
                         const std::string& filePath, const std::string& createdAt) {
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "INSERT INTO notes (title, content, filepath, created_at) VALUES (?, ?, ?, ?);";
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, nullptr) != SQLITE_OK) return -1;

    sqlite3_bind_text(stmt, 1, title.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, content.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, filePath.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, createdAt.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    int noteId = (int)sqlite3_last_insert_rowid(g_db);

    const char* ftsSql = "INSERT INTO notes_fts (rowid, title, content) VALUES (?, ?, ?);";
    if (sqlite3_prepare_v2(g_db, ftsSql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int(stmt, 1, noteId);
        sqlite3_bind_text(stmt, 2, title.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, content.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }

    // Persist wiki-style links.
    NoteStore::storeLinks(noteId, content);

    return noteId;
}

bool NoteStore::initDatabase(const std::string& dbPath) {
    if (sqlite3_open(dbPath.c_str(), &g_db) != SQLITE_OK) {
        return false;
    }
    const char* createTableSQL =
        "CREATE TABLE IF NOT EXISTS notes ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "title TEXT NOT NULL,"
        "content TEXT NOT NULL,"
        "filepath TEXT NOT NULL,"
        "created_at TEXT NOT NULL"
        ");";
    sqlite3_exec(g_db, createTableSQL, nullptr, nullptr, nullptr);

    const char* createFtsSQL =
        "CREATE VIRTUAL TABLE IF NOT EXISTS notes_fts USING fts5("
        "title, content, content_rowid='id'"
        ");";
    sqlite3_exec(g_db, createFtsSQL, nullptr, nullptr, nullptr);

    // Directed links between notes: from_id -> to_id.
    const char* createLinksSQL =
        "CREATE TABLE IF NOT EXISTS note_links ("
        "from_id INTEGER NOT NULL,"
        "to_id INTEGER NOT NULL,"
        "PRIMARY KEY (from_id, to_id)"
        ");";
    sqlite3_exec(g_db, createLinksSQL, nullptr, nullptr, nullptr);

    sqlite3_exec(g_db, "PRAGMA foreign_keys = ON;", nullptr, nullptr, nullptr);

    return true;
}

int NoteStore::createNote(const std::string& title, const std::string& content) {
    if (!g_db) return -1;

    std::string filePath = uniqueFileName(title, -1);
    if (!FileIO::saveNote(filePath, content)) return -1;

    int noteId = insertNoteRow(title, content, filePath, getCurrentTime());
    // Resolve any notes that were linking to this title before it existed.
    if (noteId > 0) refreshLinksForTitle(title);
    return noteId;
}

// Rebuilds the note list from notes/*.md. The database is gitignored, so a fresh
// copy of the project starts with no rows even though the files are still there.
void NoteStore::importNotesFromDisk() {
    if (!g_db) return;

    namespace fs = std::filesystem;
    std::error_code ec;
    if (!fs::is_directory("notes", ec)) return;

    for (const auto& entry : fs::directory_iterator("notes", ec)) {
        if (!entry.is_regular_file(ec) || entry.path().extension() != ".md") continue;

        std::string filePath = entry.path().filename().string();
        if (filePathTaken(filePath, -1)) continue;

        std::string title = entry.path().stem().string();
        std::replace(title.begin(), title.end(), '_', ' ');
        insertNoteRow(title, FileIO::readNote(filePath), filePath, getCurrentTime());
    }

    // Re-store links now that all notes are imported (resolves forward links).
    for (const auto& n : listAllNotes()) {
        storeLinks(n.id, n.content);
    }
}

Note NoteStore::getNote(int id) {
    Note note{-1, "", "", "", ""};
    if (!g_db) return note;

    const char* sql = "SELECT id, title, content, filepath, created_at FROM notes WHERE id = ?;";
    sqlite3_stmt* stmt = nullptr;

    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int(stmt, 1, id);
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            note.id = sqlite3_column_int(stmt, 0);
            const unsigned char* t = sqlite3_column_text(stmt, 1);
            const unsigned char* c = sqlite3_column_text(stmt, 2);
            const unsigned char* f = sqlite3_column_text(stmt, 3);
            const unsigned char* ca = sqlite3_column_text(stmt, 4);
            note.title = t ? (const char*)t : "";
            note.content = c ? (const char*)c : "";
            note.filePath = f ? (const char*)f : "";
            note.createdAt = ca ? (const char*)ca : "";
        }
        sqlite3_finalize(stmt);
    }
    return note;
}

std::vector<Note> NoteStore::listAllNotes() {
    std::vector<Note> list;
    if (!g_db) return list;

    const char* sql = "SELECT id, title, content, filepath, created_at FROM notes ORDER BY id DESC;";
    sqlite3_stmt* stmt = nullptr;

    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            Note n;
            n.id = sqlite3_column_int(stmt, 0);
            const unsigned char* t = sqlite3_column_text(stmt, 1);
            const unsigned char* c = sqlite3_column_text(stmt, 2);
            const unsigned char* f = sqlite3_column_text(stmt, 3);
            const unsigned char* ca = sqlite3_column_text(stmt, 4);
            n.title = t ? (const char*)t : "";
            n.content = c ? (const char*)c : "";
            n.filePath = f ? (const char*)f : "";
            n.createdAt = ca ? (const char*)ca : "";
            list.push_back(n);
        }
        sqlite3_finalize(stmt);
    }
    return list;
}

std::vector<Note> NoteStore::searchNotes(const std::string& query) {
    std::vector<Note> results;
    if (!g_db) return results;

    std::string match = ftsQuery(query);
    if (match.empty()) return results;

    const char* sql =
        "SELECT n.id, n.title, n.content, n.filepath, n.created_at "
        "FROM notes n "
        "JOIN notes_fts ON n.id = notes_fts.rowid "
        "WHERE notes_fts MATCH ? "
        "ORDER BY rank;";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, match.c_str(), -1, SQLITE_TRANSIENT);
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            Note n;
            n.id = sqlite3_column_int(stmt, 0);
            const unsigned char* t = sqlite3_column_text(stmt, 1);
            const unsigned char* c = sqlite3_column_text(stmt, 2);
            const unsigned char* f = sqlite3_column_text(stmt, 3);
            const unsigned char* ca = sqlite3_column_text(stmt, 4);
            n.title = t ? (const char*)t : "";
            n.content = c ? (const char*)c : "";
            n.filePath = f ? (const char*)f : "";
            n.createdAt = ca ? (const char*)ca : "";
            results.push_back(n);
        }
        sqlite3_finalize(stmt);
    }
    return results;
}

bool NoteStore::deleteNote(int id) {
    if (!g_db) return false;

    Note note = getNote(id);
    if (note.id != -1) {
        FileIO::deleteNote(note.filePath);
    }

    const char* sql = "DELETE FROM notes WHERE id = ?;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int(stmt, 1, id);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }

    const char* ftsSql = "DELETE FROM notes_fts WHERE rowid = ?;";
    if (sqlite3_prepare_v2(g_db, ftsSql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int(stmt, 1, id);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }

    // Remove any links involving this note.
    const char* linkSql = "DELETE FROM note_links WHERE from_id = ? OR to_id = ?;";
    if (sqlite3_prepare_v2(g_db, linkSql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int(stmt, 1, id);
        sqlite3_bind_int(stmt, 2, id);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }

    return true;
}

bool NoteStore::updateNote(int id, const std::string& title, const std::string& content) {
    if (!g_db) return false;
    if (title.empty()) return false;

    Note note = getNote(id);
    if (note.id == -1) return false;

    std::string oldTitle = note.title;

    std::string newFilePath = uniqueFileName(title, id);

    std::string oldFullPath = "notes/" + note.filePath;
    std::string newFullPath = "notes/" + newFilePath;

    if (newFilePath != note.filePath) {
        std::ifstream oldFile(oldFullPath);
        bool oldExists = oldFile.good();
        oldFile.close();
        // A note saved before this fix may have no file on disk; writing the new one is enough.
        if (oldExists && std::rename(oldFullPath.c_str(), newFullPath.c_str()) != 0) {
            return false;
        }
    }
    if (!FileIO::saveNote(newFilePath, content)) {
        return false;
    }

    const char* sql = "UPDATE notes SET title=?, content=?, filepath=? WHERE id=?;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, title.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, content.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, newFilePath.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 4, id);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    } else {
        return false;
    }

    const char* delFts = "DELETE FROM notes_fts WHERE rowid=?;";
    if (sqlite3_prepare_v2(g_db, delFts, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int(stmt, 1, id);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }

    const char* insFts = "INSERT INTO notes_fts (rowid, title, content) VALUES (?,?,?);";
    if (sqlite3_prepare_v2(g_db, insFts, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int(stmt, 1, id);
        sqlite3_bind_text(stmt, 2, title.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, content.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }

    // Persist wiki-style links (replaces old links).
    storeLinks(id, content);

    // If the title changed, re-resolve links pointing to old/new title.
    if (oldTitle != title) {
        refreshLinksForTitle(oldTitle);
        refreshLinksForTitle(title);
    }

    return true;
}

bool NoteStore::renameNote(int id, const std::string& newTitle) {
    Note note = getNote(id);
    if (note.id == -1) return false;
    return updateNote(id, newTitle, note.content);
}

void NoteStore::closeDatabase() {
    if (g_db) {
        sqlite3_close(g_db);
        g_db = nullptr;
    }
}

// Re-store links for any note whose content contains [[title]], so that
// links to a note created/renamed later get resolved.
static void refreshLinksForTitle(const std::string& title) {
    if (title.empty()) return;
    auto notes = NoteStore::listAllNotes();
    for (const auto& n : notes) {
        if (n.content.find("[[" + title + "]]") != std::string::npos) {
            NoteStore::storeLinks(n.id, n.content);
        }
    }
}

// Resolve a note title to its id (first match, case-sensitive). Returns -1 if not found.
int NoteStore::getNoteIdByTitle(const std::string& title) {
    if (!g_db) return -1;
    const char* sql = "SELECT id FROM notes WHERE title = ? LIMIT 1;";
    sqlite3_stmt* stmt = nullptr;
    int id = -1;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, title.c_str(), -1, SQLITE_TRANSIENT);
        if (sqlite3_step(stmt) == SQLITE_ROW) id = sqlite3_column_int(stmt, 0);
        sqlite3_finalize(stmt);
    }
    return id;
}

// Parses [[Title]] from content and persists the links in note_links.
// Old links for this note are first removed.
void NoteStore::storeLinks(int fromId, const std::string& content) {
    if (!g_db) return;
    // Remove any existing outgoing links for this note.
    const char* delSql = "DELETE FROM note_links WHERE from_id = ?;";
    sqlite3_stmt* delStmt = nullptr;
    if (sqlite3_prepare_v2(g_db, delSql, -1, &delStmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int(delStmt, 1, fromId);
        sqlite3_step(delStmt);
        sqlite3_finalize(delStmt);
    }
    auto titles = extractWikiLinkTitles(content);
    const char* insSql = "INSERT OR IGNORE INTO note_links (from_id, to_id) VALUES (?, ?);";
    for (const auto& title : titles) {
        int toId = getNoteIdByTitle(title);
        if (toId < 1 || toId == fromId) continue; // skip self / unresolved
        sqlite3_stmt* insStmt = nullptr;
        if (sqlite3_prepare_v2(g_db, insSql, -1, &insStmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_int(insStmt, 1, fromId);
            sqlite3_bind_int(insStmt, 2, toId);
            sqlite3_step(insStmt);
            sqlite3_finalize(insStmt);
        }
    }
}

// Notes this note links to (outgoing).
std::vector<Note> NoteStore::getLinksFrom(int noteId) {
    std::vector<Note> list;
    if (!g_db) return list;
    const char* sql = "SELECT n.id, n.title, n.content, n.filepath, n.created_at FROM notes n JOIN note_links l ON n.id = l.to_id WHERE l.from_id = ?;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int(stmt, 1, noteId);
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            Note n;
            n.id = sqlite3_column_int(stmt, 0);
            const unsigned char* t = sqlite3_column_text(stmt, 1);
            const unsigned char* c = sqlite3_column_text(stmt, 2);
            const unsigned char* f = sqlite3_column_text(stmt, 3);
            const unsigned char* ca = sqlite3_column_text(stmt, 4);
            n.title = t ? (const char*)t : "";
            n.content = c ? (const char*)c : "";
            n.filePath = f ? (const char*)f : "";
            n.createdAt = ca ? (const char*)ca : "";
            list.push_back(n);
        }
        sqlite3_finalize(stmt);
    }
    return list;
}

// Notes that link to this note (incoming / backlinks).
std::vector<Note> NoteStore::getLinksTo(int noteId) {
    std::vector<Note> list;
    if (!g_db) return list;
    const char* sql = "SELECT n.id, n.title, n.content, n.filepath, n.created_at FROM notes n JOIN note_links l ON n.id = l.from_id WHERE l.to_id = ?;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int(stmt, 1, noteId);
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            Note n;
            n.id = sqlite3_column_int(stmt, 0);
            const unsigned char* t = sqlite3_column_text(stmt, 1);
            const unsigned char* c = sqlite3_column_text(stmt, 2);
            const unsigned char* f = sqlite3_column_text(stmt, 3);
            const unsigned char* ca = sqlite3_column_text(stmt, 4);
            n.title = t ? (const char*)t : "";
            n.content = c ? (const char*)c : "";
            n.filePath = f ? (const char*)f : "";
            n.createdAt = ca ? (const char*)ca : "";
            list.push_back(n);
        }
        sqlite3_finalize(stmt);
    }
    return list;
}

// Every stored link, for the graph view.
std::vector<NoteLink> NoteStore::getAllLinks() {
    std::vector<NoteLink> links;
    if (!g_db) return links;
    const char* sql = "SELECT from_id, to_id FROM note_links;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            links.push_back({sqlite3_column_int(stmt, 0), sqlite3_column_int(stmt, 1)});
        }
        sqlite3_finalize(stmt);
    }
    return links;
}