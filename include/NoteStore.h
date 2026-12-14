#pragma once
#include <string>
#include <vector>
#include <utility>

// A single note.
struct Note {
    int id;
    std::string title;
    std::string content;
    std::string filePath;
    std::string createdAt;
};

// One directed link: note `from` links to note `to`.
using NoteLink = std::pair<int, int>;

class NoteStore {
public:
    static bool initDatabase(const std::string& dbPath = "notes.db");
    static int createNote(const std::string& title, const std::string& content);
    // Adds notes/*.md files that the database does not know about yet.
    static void importNotesFromDisk();
    static Note getNote(int id);
    static std::vector<Note> listAllNotes();
    static std::vector<Note> searchNotes(const std::string& query);
    static bool deleteNote(int id);
    static bool updateNote(int id, const std::string& title, const std::string& content);
    static bool renameNote(int id, const std::string& newTitle);
    static void closeDatabase();

    // --- Wiki-style [[links]] ---

    // Resolve a note title to its id (first match, case-sensitive). -1 if not found.
    static int getNoteIdByTitle(const std::string& title);

    // Notes this note links to (outgoing).
    static std::vector<Note> getLinksFrom(int noteId);
    // Notes that link to this note (incoming / backlinks).
    static std::vector<Note> getLinksTo(int noteId);
    // Every stored link, for the graph view.
    static std::vector<NoteLink> getAllLinks();

    // Parse [[Title]] from content and persist the links. Called on create/update.
    static void storeLinks(int fromId, const std::string& content);

    // --- Tags, daily notes ---

    // Unique #tags found in a note body, in order of appearance.
    static std::vector<std::string> extractTags(const std::string& content);

    // Creates notes/Daily/YYYY-MM-DD.md if missing and returns its id.
    static int createDailyNote();

    // --- Folders ---

    // Folder paths that exist under notes/ (e.g. "Daily", "a/b").
    static std::vector<std::string> listFolderNames();
    // Creates notes/<folder>/ (supports nested "a/b" paths); returns true on success.
    static bool createFolder(const std::string& folderName);
    // Moves a note into a folder (supports nested "a/b"): new filePath "a/b/name.md".
    static bool moveNoteToFolder(int noteId, const std::string& targetFolder);
    // Renames or moves a folder (supports nested "a/b"): updates directory and note filepaths.
    static bool renameFolder(const std::string& oldName, const std::string& newName);
    // Deletes an empty folder (directory only, must have no notes or subfolders).
    static bool deleteFolder(const std::string& folderName);
};