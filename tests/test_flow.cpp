#undef NDEBUG
#include <iostream>
#include <cassert>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include "../include/NoteStore.h"
#include "../include/PdfExport.h"
#include "../include/DocxExport.h"
#include "../include/PluginLoader.h"
#include "../include/PreviewEngine.h"
#include "../include/SimpleJson.h"
#include "../include/FileIO.h"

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
    // Half a word must still match ("QuickSor" -> "QuickSort"), and odd input must not throw.
    assert(!NoteStore::searchNotes("QuickSor").empty() && "Prefix search failed");
    assert(NoteStore::searchNotes("\"(*").empty() && "Garbage query should be ignored");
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
    assert(heading.find("<h1 data-line=\"1\">Title</h1>") != std::string::npos && "Heading broken");
    assert(heading.find("<li data-line=\"2\">one</li>") != std::string::npos && "List broken");
    std::string listBold = PreviewEngine::markdownToHtml("- **fast** search");
    assert(listBold.find("<li data-line=\"1\"><strong>fast</strong> search</li>") != std::string::npos && "Bold inside a bullet not rendered");
    std::cout << "[PASS] 11. Markdown renders and HTML is escaped" << std::endl;

    // 12. Titles that are not valid file names must still save
    std::string oddTitle = "A/B: C*D? \"E\" <F>|G";
    int oddId = NoteStore::createNote(oddTitle, "odd body");
    assert(oddId > 0 && "Note with a bad-for-Windows title was not created");
    Note oddNote = NoteStore::getNote(oddId);
    assert(fs::exists("notes/" + oddNote.filePath) && "No file written for odd title");
    assert(FileIO::readNote(oddNote.filePath) == "odd body" && "Odd-title file content wrong");
    assert(NoteStore::updateNote(oddId, oddTitle, "odd body v2") && "Editing odd-title note failed");
    assert(FileIO::readNote(NoteStore::getNote(oddId).filePath) == "odd body v2" && "Odd-title edit not saved");
    std::cout << "[PASS] 12. Titles with / : * ? keep saving and editing" << std::endl;

    // 13. Same title twice gets its own file, and very long titles still work
    int copyA = NoteStore::createNote("Same Title", "first");
    int copyB = NoteStore::createNote("Same Title", "second");
    Note noteA = NoteStore::getNote(copyA);
    Note noteB = NoteStore::getNote(copyB);
    assert(copyA != copyB && noteA.filePath != noteB.filePath && "Two notes share one file");
    assert(FileIO::readNote(noteA.filePath) == "first" && "First note file overwritten");
    assert(FileIO::readNote(noteB.filePath) == "second" && "Second note file wrong");
    int longId = NoteStore::createNote(std::string(300, 'x'), "long title");
    assert(longId > 0 && fs::exists("notes/" + NoteStore::getNote(longId).filePath) && "Long title lost its file");
    std::cout << "[PASS] 13. Duplicate and very long titles get safe files" << std::endl;

    NoteStore::deleteNote(oddId);
    NoteStore::deleteNote(copyA);
    NoteStore::deleteNote(copyB);
    NoteStore::deleteNote(longId);

    // 15. Wiki-style [[links]] are stored and backlinks resolve
    int wA = NoteStore::createNote("Wiki A", "See [[Wiki B]] for details.");
    int wB = NoteStore::createNote("Wiki B", "Linked from [[Wiki A]].");
    auto fromA = NoteStore::getLinksFrom(wA);
    bool aLinksToB = false;
    for (const auto& r : fromA) if (r.id == wB) aLinksToB = true;
    assert(aLinksToB && "Wiki A should link to Wiki B");
    auto toB = NoteStore::getLinksTo(wB);
    bool bLinkedByA = false;
    for (const auto& r : toB) if (r.id == wA) bLinkedByA = true;
    assert(bLinkedByA && "Wiki B should be linked from Wiki A");
    assert(NoteStore::getNoteIdByTitle("Wiki B") == wB && "getNoteIdByTitle should resolve title");
    auto all = NoteStore::getAllLinks();
    bool foundPair = false;
    for (const auto& l : all) if (l.first == wA && l.second == wB) foundPair = true;
    assert(foundPair && "getAllLinks should include A->B");
    NoteStore::deleteNote(wA);
    NoteStore::deleteNote(wB);
    std::cout << "[PASS] 15. Wiki links stored and backlinks resolved" << std::endl;

    // 16. Preview renders [[links]] as clickable anchors
    int lt = NoteStore::createNote("LinkTarget", "target body");
    auto renderer = [](const std::string& title, const std::string& alias) -> std::string {
        int id = NoteStore::getNoteIdByTitle(title);
        if (id < 1) return "";
        return "<a class=\"wikilink\" data-id=\"" + std::to_string(id) + "\">" + alias + "</a>";
    };
    std::string linked = PreviewEngine::markdownToHtml("Read [[LinkTarget]] now.", renderer);
    assert(linked.find("data-id=\"" + std::to_string(lt) + "\"") != std::string::npos && "Wikilink not rendered");
    assert(linked.find("LinkTarget") != std::string::npos && "Link text missing");
    std::string unresolved = PreviewEngine::markdownToHtml("See [[Missing Note]] here.", renderer);
    assert(unresolved.find("Missing Note") != std::string::npos && "Unresolved link text missing");
    assert(unresolved.find("data-id") == std::string::npos && "Unresolved link should not have data-id");
    NoteStore::deleteNote(lt);
    std::cout << "[PASS] 16. Preview renders [[links]] as anchors" << std::endl;

    // 17. Daily notes are idempotent (same day returns same id)
    NoteStore::closeDatabase();
    fs::remove("test_notes.db");
    NoteStore::initDatabase("test_notes.db");
    fs::create_directories("notes/Daily");
    int d1 = NoteStore::createDailyNote();
    assert(d1 > 0 && "Daily note creation failed");
    Note d1n = NoteStore::getNote(d1);
    assert(d1n.filePath.find("Daily/") != std::string::npos && "Daily filePath wrong");
    assert(d1n.content.find("# Daily ") != std::string::npos && "Daily heading missing");
    assert(d1n.content.find("#daily") != std::string::npos && "Daily tag missing");
    int d2 = NoteStore::createDailyNote();
    assert(d2 == d1 && "Second createDailyNote should return same id (idempotent)");
    NoteStore::deleteNote(d1);
    fs::remove("notes/Daily/" + fs::path(d1n.filePath).filename().string());
    std::cout << "[PASS] 17. Daily notes are idempotent (same day returns same id)" << std::endl;

    // 18. extractTags guards code fences and returns unique #tags
    assert(NoteStore::extractTags("#tag1\n#tag2\n#tag1").size() == 2 && "Duplicate tag filter failed");
    assert(NoteStore::extractTags("```js\n#tag in fence\n```").size() == 0 && "Tag inside code fence detected");
    assert(NoteStore::extractTags("```python\nprint('hello')\n```\nsome #tag").size() == 1 && "Tag after code fence missed");
    std::cout << "[PASS] 18. extractTags guards code fences and returns unique #tags" << std::endl;

    // 19. data-line anchors land on every preview block
    {
        std::string h = PreviewEngine::markdownToHtml("# Title\n\npara one\n\npara two\n\n- a\n- b");
        assert(h.find("data-line=\"1\"") != std::string::npos && "First block missing data-line 1");
        assert(h.find("data-line=\"3\"") != std::string::npos && "para one missing data-line 3");
        assert(h.find("data-line=\"5\"") != std::string::npos && "para two missing data-line 5");
        assert(h.find("data-line=\"7\"") != std::string::npos && "list block missing data-line 7");
        std::cout << "[PASS] 19. Preview blocks carry data-line anchors" << std::endl;
    }

    // 14. Note files are re-imported if the database loses them, and only once
    fs::create_directories("notes");
    FileIO::saveNote("import_probe.md", "probe body");
    NoteStore::closeDatabase();
    fs::remove("test_notes.db");
    assert(NoteStore::initDatabase("test_notes.db") && "Re-init after database loss failed");

    auto countProbe = []() {
        int found = 0;
        for (const auto& note : NoteStore::listAllNotes()) {
            if (note.filePath == "import_probe.md") ++found;
        }
        return found;
    };
    NoteStore::importNotesFromDisk();
    assert(countProbe() == 1 && "Note file on disk was not imported");
    NoteStore::importNotesFromDisk();
    assert(countProbe() == 1 && "Second import duplicated the note");
    fs::remove("notes/import_probe.md");
    std::cout << "[PASS] 14. Note files return after database loss, without duplicates" << std::endl;

    // 14b. Recursive import picks up subfolder notes (filePath = "sub/x.md")
    fs::create_directories("notes/sub");
    FileIO::saveNote("sub/x.md", "probe body");
    NoteStore::closeDatabase();
    fs::remove("test_notes.db");
    assert(NoteStore::initDatabase("test_notes.db") && "Re-init after database loss failed");
    NoteStore::importNotesFromDisk();
    int subCount = 0;
    for (const auto& note : NoteStore::listAllNotes()) {
        if (note.filePath == "sub/x.md") ++subCount;
    }
    assert(subCount == 1 && "Subfolder note not imported with relative path");
    NoteStore::importNotesFromDisk();
    subCount = 0;
    for (const auto& note : NoteStore::listAllNotes()) {
        if (note.filePath == "sub/x.md") ++subCount;
    }
    assert(subCount == 1 && "Second import duplicated the subfolder note");
    fs::remove("notes/sub/x.md");
    fs::remove("notes/sub");
    std::cout << "[PASS] 14b. Recursive import picks up subfolder notes (filePath = \"sub/x.md\")" << std::endl;

    // 20. Deeper folder nesting (a/b/c.md)
    {
        fs::remove_all("notes/nest_a");
        fs::remove_all("notes/nest_x");

        assert(NoteStore::createFolder("nest_a/nest_b") && "Nested createFolder failed");
        assert(fs::is_directory("notes/nest_a/nest_b") && "Nested dir not on disk");
        assert(!NoteStore::createFolder("../escape") && "Traversal folder must fail");
        assert(!NoteStore::createFolder("nest_a/../x") && "Nested traversal must fail");
        assert(!NoteStore::createFolder("nest_a//nest_b") && "Empty segment must fail");
        assert(!NoteStore::createFolder("") && "Empty folder must fail");

        int nid = NoteStore::createNote("Nested Note", "inside nested folder");
        assert(nid > 0 && "Failed to create note before move");
        assert(!NoteStore::moveNoteToFolder(nid, "../bad") && "Traversal move must fail");
        assert(NoteStore::moveNoteToFolder(nid, "nest_a/nest_b") && "moveNoteToFolder(a/b) failed");

        Note moved = NoteStore::getNote(nid);
        assert(moved.filePath == "nest_a/nest_b/Nested_Note.md" && "Moved filePath mismatch");
        assert(fs::exists("notes/nest_a/nest_b/Nested_Note.md") && "Moved file missing on disk");

        // Editing a nested note must keep it in its nested folder.
        assert(NoteStore::updateNote(nid, "Nested Note v2", "updated nested body") && "Nested updateNote failed");
        Note edited = NoteStore::getNote(nid);
        assert(edited.filePath == "nest_a/nest_b/Nested_Note_v2.md" && "updateNote moved note out of nested folder");
        assert(fs::exists("notes/nest_a/nest_b/Nested_Note_v2.md") && "Updated nested file missing");

        // listFolderNames returns both parent and child folders.
        auto folders = NoteStore::listFolderNames();
        assert(std::find(folders.begin(), folders.end(), "nest_a") != folders.end() && "Parent folder missing");
        assert(std::find(folders.begin(), folders.end(), "nest_a/nest_b") != folders.end() && "Child folder missing");

        // Rename nested folder and verify note filepath updates.
        assert(!NoteStore::renameFolder("nest_a", "nest_a/self") && "Renaming folder into itself must fail");
        assert(NoteStore::renameFolder("nest_a/nest_b", "nest_a/nest_c") && "Nested renameFolder failed");
        Note afterRename = NoteStore::getNote(nid);
        assert(afterRename.filePath == "nest_a/nest_c/Nested_Note_v2.md" && "Note filePath not updated on folder rename");
        assert(fs::exists("notes/nest_a/nest_c/Nested_Note_v2.md") && "Renamed folder note missing on disk");

        // Deleting non-empty folder must fail; deleting empty folders succeeds.
        assert(!NoteStore::deleteFolder("nest_a/nest_c") && "Non-empty nested folder deleted");
        assert(NoteStore::deleteNote(nid) && "Failed to delete nested note");
        assert(NoteStore::deleteFolder("nest_a/nest_c") && "Empty nested folder delete failed");
        assert(NoteStore::deleteFolder("nest_a") && "Empty parent folder delete failed");

        // Moving directly into a brand-new 3-level folder creates missing dirs and survives re-import.
        int deepId = NoteStore::createNote("Deep Note", "level 3");
        assert(NoteStore::moveNoteToFolder(deepId, "nest_x/nest_y/nest_z") && "3-level moveNoteToFolder failed");
        assert(NoteStore::getNote(deepId).filePath == "nest_x/nest_y/nest_z/Deep_Note.md");
        NoteStore::closeDatabase();
        fs::remove("test_notes.db");
        assert(NoteStore::initDatabase("test_notes.db"));
        NoteStore::importNotesFromDisk();
        bool foundDeep = false;
        for (const auto& note : NoteStore::listAllNotes()) {
            if (note.filePath == "nest_x/nest_y/nest_z/Deep_Note.md") { foundDeep = true; break; }
        }
        assert(foundDeep && "3-level nested note not re-imported");
        fs::remove_all("notes/nest_x");

        std::cout << "[PASS] 20. Deeper folder nesting (a/b/c.md create, move, update, list, rename, delete, import)" << std::endl;
    }

    // 21. Manual ZIP+XML DOCX export
    {
        const std::string testDocx = "test_output.docx";
        fs::remove(testDocx);
        const std::string md =
            "# Heading One\n"
            "Paragraph with **bold**, *italic*, `code`, ~~old~~, [[Wiki|Alias]], and <tag>&text.\n\n"
            "- [x] Done task\n"
            "- Plain bullet\n"
            "1. First item\n\n"
            "> Quoted line\n\n"
            "```cpp\nint x = 1 & 2;\n```\n\n"
            "| Key | Val |\n"
            "| --- | --- |\n"
            "| A | B |\n";
        assert(DocxExport::exportNoteToDocx("Docx <Test> & Title", md, testDocx) && "DOCX export failed");
        assert(fs::exists(testDocx) && fs::file_size(testDocx) > 100 && "DOCX file empty or missing");

        std::ifstream f(testDocx, std::ios::binary);
        std::ostringstream ss;
        ss << f.rdbuf();
        std::string raw = ss.str();
        assert(raw.size() >= 26 && raw[0] == 'P' && raw[1] == 'K' && raw[2] == 3 && raw[3] == 4 && "Missing PKZIP local header");
        assert(raw.find("PK\x05\x06") != std::string::npos && "Missing PKZIP EOCD");
        assert(raw.find("[Content_Types].xml") != std::string::npos && "Missing [Content_Types].xml");
        assert(raw.find("_rels/.rels") != std::string::npos && "Missing _rels/.rels");
        assert(raw.find("word/_rels/document.xml.rels") != std::string::npos && "Missing document.xml.rels");
        assert(raw.find("word/styles.xml") != std::string::npos && "Missing word/styles.xml");
        assert(raw.find("word/document.xml") != std::string::npos && "Missing word/document.xml");
        assert(raw.find("&lt;tag&gt;&amp;text") != std::string::npos && "Body XML not escaped");
        assert(raw.find("Docx &lt;Test&gt; &amp; Title") != std::string::npos && "Title XML not escaped");
        f.close();
        fs::remove(testDocx);
        std::cout << "[PASS] 21. Export Note to DOCX (manual PKZIP + OOXML)" << std::endl;
    }

    // 22. PluginLoader discovery & traversal guard
    {
        auto plugins = PluginLoader::listPlugins();
        bool foundSample = false;
        for (const auto& p : plugins) {
            if (p.id == "reading-stats" && p.name == "Reading Stats" && p.entry == "main.js") {
                foundSample = true;
            }
        }
        assert(foundSample && "Built-in reading-stats plugin not discovered");

        std::string code;
        assert(PluginLoader::readPluginCode("reading-stats", code) && "Failed to read reading-stats main.js");
        assert(code.find("registerCommand") != std::string::npos && "Plugin script missing registerCommand");
        assert(!PluginLoader::readPluginCode("../evil", code) && "Traversal plugin id must fail");
        assert(!PluginLoader::readPluginCode("missing_plugin_xyz", code) && "Unknown plugin must fail");

        // Reject manifest with traversal entry
        fs::create_directories("plugins/bad_entry_probe");
        {
            std::ofstream mf("plugins/bad_entry_probe/plugin.json");
            mf << "{\"name\":\"Bad\",\"entry\":\"../../secret.js\"}";
        }
        for (const auto& p : PluginLoader::listPlugins()) {
            assert(p.id != "bad_entry_probe" && "Manifest with traversal entry must be skipped");
        }
        assert(!PluginLoader::readPluginCode("bad_entry_probe", code) && "Traversal entry must fail to read");
        fs::remove_all("plugins/bad_entry_probe");

        std::cout << "[PASS] 22. PluginLoader discovery and path-traversal sandbox guard" << std::endl;
    }

    NoteStore::closeDatabase();
    fs::remove("test_notes.db");
    fs::remove(testPdf);

    std::cout << "========================================" << std::endl;
    std::cout << "  ALL TESTS PASSED! (100% SUCCESS)       " << std::endl;
    std::cout << "========================================" << std::endl;
    return 0;
}