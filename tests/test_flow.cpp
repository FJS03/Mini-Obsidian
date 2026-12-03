#include <iostream>
#include <cassert>
#include <filesystem>
#include "../include/NoteStore.h"
#include "../include/PdfExport.h"
#include "../include/PreviewEngine.h"
#include "../include/SimpleJson.h"

namespace fs = std::filesystem;

int main() {
    std::cout << "\n========================================" << std::endl;
    std::cout << "  RUNNING MINI-OBSIDIAN TEST SUITE      " << std::endl;
    std::cout << "========================================" << std::endl;

    fs::remove("test_notes.db");

    bool dbOk = NoteStore::initDatabase("test_notes.db");
    assert(dbOk && "Database initialization failed");
    std::cout << "[PASS] 1. Database initialized successfully" << std::endl;

    int id = NoteStore::createNote("Algorithms", "# Sorting\nQuickSort runs in O(N log N) average time.");
    assert(id > 0 && "Note creation failed");
    std::cout << "[PASS] 2. Create Note (Generated ID: " << id << ")" << std::endl;

    Note n = NoteStore::getNote(id);
    assert(n.title == "Algorithms" && "Title mismatch");
    assert(!n.content.empty() && "Content is empty");
    std::cout << "[PASS] 3. Read Note from disk & database" << std::endl;

    auto searchResults = NoteStore::searchNotes("QuickSort");
    assert(!searchResults.empty() && "Search failed to find keyword");
    bool foundOurNote = false;
    for (const auto& r : searchResults) {
        if (r.id == id) { foundOurNote = true; break; }
    }
    assert(foundOurNote && "Search did not return our created note");
    std::cout << "[PASS] 4. FTS5 Full-Text Search ('QuickSort' found instantly)" << std::endl;

    std::string testPdf = "test_output.pdf";
    bool pdfOk = PdfExport::exportNoteToPdf(n.title, n.content, testPdf);
    assert(pdfOk && "PDF export failed");
    std::cout << "[PASS] 5. Export Note to PDF ('test_output.pdf' generated)" << std::endl;

    // 6. Test UPDATE
    bool updOk = NoteStore::updateNote(id, "Algorithms v2", "# Sorting\nMergeSort is stable.");
    assert(updOk && "Update failed");
    Note updated = NoteStore::getNote(id);
    assert(updated.title == "Algorithms v2" && "Updated title mismatch");
    assert(updated.content.find("MergeSort") != std::string::npos && "Updated content mismatch");
    auto updSearch = NoteStore::searchNotes("MergeSort");
    bool foundUpdated = false;
    for (const auto& r : updSearch) if (r.id == id) { foundUpdated = true; break; }
    assert(foundUpdated && "Search did not find updated content");
    auto oldSearch = NoteStore::searchNotes("QuickSort");
    bool foundOld = false;
    for (const auto& r : oldSearch) if (r.id == id) { foundOld = true; break; }
    assert(!foundOld && "Old content still searchable after update");
    std::cout << "[PASS] 6. Update Note (title + content + FTS5 re-index)" << std::endl;

    // 7. Test RENAME
    bool renOk = NoteStore::renameNote(id, "Renamed Note");
    assert(renOk && "Rename failed");
    Note renamed = NoteStore::getNote(id);
    assert(renamed.title == "Renamed Note" && "Renamed title mismatch");
    assert(renamed.content.find("MergeSort") != std::string::npos && "Content lost on rename");
    std::cout << "[PASS] 7. Rename Note (title + filename, content preserved)" << std::endl;

    // 8. Test validation
    assert(!NoteStore::updateNote(id, "", "x") && "Empty title should fail");
    assert(!NoteStore::updateNote(99999, "x", "y") && "Unknown id should fail");
    std::cout << "[PASS] 8. Update validation (empty title / unknown id)" << std::endl;

    // 9. Test DELETE
    bool delOk = NoteStore::deleteNote(id);
    assert(delOk && "Delete failed");
    Note deletedNote = NoteStore::getNote(id);
    assert(deletedNote.id == -1 && "Note still exists after deletion");
    std::cout << "[PASS] 9. Delete Note & cleanup verified" << std::endl;

    // 10. Test JSON decoding (what the web page sends back for a saved note)
    std::string title, content;
    assert(jsonStringField("{\"title\":\"a\\nb\",\"content\":\"say \\\"hi\\\"\"}", "title", title));
    assert(title == "a\nb" && "Newline escape not decoded");
    assert(jsonStringField("{\"title\":\"a\\nb\",\"content\":\"say \\\"hi\\\"\"}", "content", content));
    assert(content == "say \"hi\"" && "Quote escape not decoded");
    std::string missing;
    assert(!jsonStringField("{}", "title", missing) && "Missing key must report false");
    assert(jsonEscape("a\nb") == "a\\nb" && "Escape mismatch");
    std::cout << "[PASS] 10. JSON string decode (\\n, \\\", missing key)" << std::endl;

    // 11. Test HTML escaping (note text must never become live HTML)
    std::string escaped = PreviewEngine::markdownToHtml("<script>alert(1)</script>");
    assert(escaped.find("<script>") == std::string::npos && "Script tag was not escaped");
    assert(escaped.find("&lt;script&gt;") != std::string::npos && "Escaped text missing");
    std::string heading = PreviewEngine::markdownToHtml("# Title\n- one\n- two");
    assert(heading.find("<h1>Title</h1>") != std::string::npos && "Heading broken");
    assert(heading.find("<li>one</li>") != std::string::npos && "List broken");
    std::cout << "[PASS] 11. Markdown renders and HTML is escaped" << std::endl;

    NoteStore::closeDatabase();
    fs::remove("test_notes.db");
    fs::remove(testPdf);

    std::cout << "========================================" << std::endl;
    std::cout << "  ALL TESTS PASSED! (100% SUCCESS)       " << std::endl;
    std::cout << "========================================" << std::endl;
    return 0;
}