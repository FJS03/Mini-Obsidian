#pragma once
#include <string>
#include <vector>

struct Note {
    int id;
    std::string title;
    std::string content;
    std::string filePath;
    std::string createdAt;
};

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
};