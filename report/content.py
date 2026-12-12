# -*- coding: utf-8 -*-
"""All report text in one place, so the Word and LaTeX versions cannot drift."""

TITLE = "MINI-OBSIDIAN"
COURSE = "CSE 100: Software Development Project I"
DEPT = "DEPARTMENT OF COMPUTER SCIENCE AND ENGINEERING"
UNIVERSITY = "BANGLADESH UNIVERSITY OF BUSINESS AND TECHNOLOGY (BUBT)"
DATE = "<Submission Date>"
SUPERVISOR = "<Supervisor Name>"
REPO = "https://github.com/FJS03/Mini-Obsidian"

STUDENTS = [
    ("<Student 1 Name>", "<ID>", "<Intake>"),
    ("<Student 2 Name>", "<ID>", "<Intake>"),
    ("<Student 3 Name>", "<ID>", "<Intake>"),
]

ABSTRACT = (
    "Mini-Obsidian is a lightweight Markdown note-taking application written in modern C++17. "
    "It keeps every note as a plain .md file on disk, indexes the notes in SQLite with the FTS5 "
    "full-text search extension, and shows a dark Markdown preview while the user types. Notes can "
    "be exported to PDF with one click. The program itself is a single 1.9 MB executable: it starts "
    "a small HTTP server on 127.0.0.1:8080 and serves a web interface that is compiled into the "
    "binary, so the user gets a modern interface without shipping a browser engine. "
    "The project is built from 15 source files and 1,406 lines of our own code, supported by two "
    "third-party single-header libraries (cpp-httplib for HTTP and the SQLite amalgamation for the "
    "database). A 14-check automated test suite covers the database, search index, file handling, "
    "Markdown rendering, HTML escaping and recovery after database loss, and it passes on both the "
    "MSVC and MinGW compilers. This report explains the problem the project solves, the existing "
    "alternatives, the design (architecture, use case, context diagram, data flow diagram, database "
    "schema and flowchart), the implementation of each module, a short user manual, and the "
    "limitations and future work."
)

ACKNOWLEDGEMENT = (
    "We would like to express our sincere gratitude to our project supervisor, "
    f"{SUPERVISOR}, Assistant Professor, Department of Computer Science and Engineering, "
    "Bangladesh University of Business and Technology (BUBT), for their guidance and support "
    "throughout the development of this project.\n\n"
    "We are also grateful to the Department of Computer Science and Engineering for providing "
    "the academic environment and resources needed to complete this software development project.\n\n"
    "Finally, we would like to thank everyone who contributed directly or indirectly to the "
    "successful completion of Mini-Obsidian."
)

BLOCKS = []
B = BLOCKS.append

# --------------------------------------------------------------------- 1
B(("chapter", "INTRODUCTION"))

B(("h2", "1.1 Problem Specification"))
B(("p", "Most popular note-taking applications today are built with Electron: Obsidian, Notion and "
        "Joplin all ship a complete copy of a web browser engine next to their own code. That design "
        "makes them pleasant to use but heavy. A fresh Obsidian installation needs more than a "
        "hundred megabytes of disk space, and the running application regularly uses several hundred "
        "megabytes of memory just to display a page of text. On a low-end laptop, or on a machine "
        "that is already busy with a compiler and a browser, that cost is noticeable."))
B(("p", "A second problem is ownership. Several of these applications store notes in a proprietary "
        "database or in the cloud by default. A student who writes revision notes in such an "
        "application cannot simply open the folder and read the notes; if the account is lost, the "
        "notes are effectively lost with it. A third problem is that the note tools we used while "
        "learning to program are either too simple (a text box with no search) or too complex (a "
        "workspace with plugins, accounts and sync) for the small job of writing and finding a note "
        "quickly."))
B(("p", "Mini-Obsidian was built to test a different trade-off: keep the interface modern, but make "
        "the program small, local and transparent. A note is a plain Markdown file that can be opened "
        "in Notepad. The application adds instant search, a live preview and PDF export on top of "
        "those files, and nothing else leaves the computer."))

B(("h2", "1.2 Objectives"))
B(("bullets", [
    "Store every note as a plain Markdown file in a normal folder, so notes outlive the program.",
    "Provide instant full-text search over titles and note bodies, using SQLite FTS5 rather than a "
    "hand-written scan.",
    "Show a formatted preview of the note while the user is typing, without a page reload.",
    "Export any note to a PDF file with a single click.",
    "Keep the shipped program small and self-contained: one executable, no installer, no framework "
    "and no cloud service.",
    "Prove the behaviour with an automated test suite that runs on every build, and document the "
    "system well enough for another student to continue the work.",
]))

B(("h2", "1.3 Scope"))
B(("p", "The delivered system covers four jobs: creating, editing, finding and exporting notes. "
        "Notes are written in a small, clearly defined subset of Markdown: headings, bold, italics, "
        "bullet lists and paragraphs. The interface has two front ends that share the same storage "
        "layer: a dark web interface, which is the default, and a terminal menu that is started with "
        "the --cli switch."))
B(("p", "Several things are deliberately outside the scope of this version. There is no user account "
        "or login, no synchronisation between machines, no mobile application and no image "
        "attachment. Markdown tables, links and embedded pictures are not rendered. The PDF export "
        "uses the Microsoft Edge or Google Chrome print engine that is already installed on Windows, "
        "so it is a Windows feature; the rest of the application is portable C++."))

B(("h2", "1.4 Organization of Project Report"))
B(("p", "Chapter 1 introduces the project, the problem, the objectives, the scope and the structure "
        "of this report. Chapter 2 compares the existing note applications and lists the technical "
        "documents the design relies on. Chapter 3 presents the tools, the development model, the "
        "system architecture, the use case, context and data flow diagrams, the database schema and "
        "the main algorithm. Chapter 4 explains how each module was implemented, including the "
        "interface, the server routes, the search engine and the PDF pipeline. Chapter 5 is the user "
        "manual: requirements and a walk-through of every screen. Chapter 6 concludes the report and "
        "lists limitations and future work. Appendix A prints the most important source files with an "
        "implementation summary, and Appendix B prints the complete source of the project."))

# --------------------------------------------------------------------- 2
B(("chapter", "BACKGROUND"))

B(("h2", "2.1 Existing System Analysis"))
B(("p", "Four applications were examined before the design was fixed: Obsidian, Notion, Joplin and "
        "Microsoft OneNote. All four solve the note-taking problem well; they differ in weight, in "
        "where the data lives and in how easily another program can read it."))
B(("table", "Table 2.1: Comparison of existing note applications",
   ["Application", "Built with", "Where notes live", "Search", "Cost"],
   [
       ["Obsidian", "Electron", "Local Markdown files, optional paid sync", "Fast, built-in index", "Free for personal use"],
       ["Notion", "Web app", "Notion cloud only", "Server-side", "Free tier, paid plans"],
       ["Joplin", "Electron / React Native", "Local SQLite, optional sync", "Built-in full-text", "Free, open source"],
       ["OneNote", "Native + cloud", "OneDrive", "Server-side", "Included with Microsoft 365"],
       ["Mini-Obsidian", "C++17 + embedded web UI", "Local Markdown files + local SQLite index", "SQLite FTS5", "Free, open source"],
   ]))
B(("p", "The comparison shows what is worth copying and what is worth dropping. Worth copying: "
        "Markdown as the storage format (readable without the program), a dark interface that is "
        "comfortable for long sessions, and instant search that returns results while the user types. "
        "Worth dropping: the browser engine, the account system, the plugin platform and the sync "
        "service. Those four items are the main reason the existing tools are heavy, and none of them "
        "is needed to write a revision note."))
B(("p", "The second design question was the interface. Shipping a native desktop toolkit would have "
        "meant learning a second framework and rebuilding text editing, scrolling and styling by "
        "hand. Using the browser that is already on every machine gives a modern, accessible editor "
        "for free, provided the program can serve pages and answer requests. That is why the "
        "architecture in Chapter 3 is a small HTTP server inside a C++ program."))

B(("h2", "2.2 Supporting Literatures"))
B(("p", "Five references shaped the implementation and are cited again where the relevant decision "
        "is explained."))
B(("bullets", [
    "The SQLite FTS5 documentation [1] describes the virtual table, the MATCH operator and the "
    "prefix query syntax used for instant search.",
    "The CommonMark specification [2] defines the Markdown constructs that the preview engine "
    "supports, which is a deliberate subset of the full specification.",
    "The cpp-httplib README [3] documents the single-header HTTP server and client used for the web "
    "interface, including the regular-expression route syntax.",
    "The Chromium headless printing documentation [4] describes the --headless --print-to-pdf "
    "command line that converts the generated HTML page into a PDF file.",
    "The CMake documentation [5] and the Microsoft C++ language reference [6] were used for the "
    "build system and the C++17 features (std::filesystem, std::optional-free plain structures).",
]))

# --------------------------------------------------------------------- 3
B(("chapter", "SYSTEM ANALYSIS & DESIGN"))

B(("h2", "3.1 Technology & Tools"))
B(("table", "Table 3.1: Technologies and tools used",
   ["Layer", "Technology", "Why it was chosen"],
   [
       ["Language", "C++17", "Required by the course; gives direct control of files, memory and "
        "processes without a runtime."],
       ["Build", "CMake 3.15+", "One recipe builds with both MSVC and MinGW, and the same file is "
        "used by the CI workflow."],
       ["HTTP", "cpp-httplib (single header)", "A complete server in one header; no framework, no "
        "linker flags beyond winsock."],
       ["Database", "SQLite 3 with FTS5", "A file-based database that needs no server, plus a "
        "full-text index that answers queries in milliseconds."],
       ["Front end", "HTML, CSS, JavaScript", "Served from the binary; no Node.js, no bundler and no "
        "build step."],
       ["PDF", "Microsoft Edge / Google Chrome headless", "Already installed on Windows; prints the "
        "preview page exactly as it looks."],
       ["Version control", "Git and GitHub", "History of the work, and a public home for the source "
        "and the demo film."],
       ["Editor", "Visual Studio Code", "C++ editing and debugging with CMake integration."],
   ]))
B(("p", "Two of these choices deserve a note. First, cpp-httplib and the SQLite amalgamation are the "
        "only third-party code in the project, and both are single-header or single-file libraries "
        "that are copied into include/ rather than fetched by a package manager. That keeps the build "
        "reproducible on a machine with no internet connection, which mattered because the project "
        "had to be built on more than one computer. Second, using the installed browser for PDF "
        "output avoids adding a PDF library such as wkhtmltopdf or a LaTeX installation to the "
        "machine; the cost is that the feature depends on Edge or Chrome being present."))

B(("h2", "3.2 Model & Diagram"))

B(("h3", "3.2.1 Model"))
B(("p", "The system uses a client-server model inside one process. The executable owns the data: it "
        "opens the database, reads and writes the Markdown files, and answers HTTP requests. The "
        "browser is a thin client: it draws the interface, sends JSON requests and renders the JSON "
        "that comes back. Because the server binds to the loopback address 127.0.0.1, the traffic "
        "never leaves the computer and no firewall rule is needed."))
B(("p", "The model has three useful consequences. The interface can be changed by editing HTML and "
        "CSS inside one string, with no rebuild of a user interface toolkit. The same data layer can "
        "be driven by the terminal menu, which is how the automated tests exercise it. And because "
        "the process is the only writer, the database and the files cannot disagree for longer than "
        "the duration of one request."))

B(("h3", "3.2.2 System Architecture"))
B(("figure", "fig-architecture.png", "Figure 3.1: System Architecture of Mini-Obsidian", 6.3))
B(("p", "Figure 3.1 shows the four layers. At the top, the browser holds the interface that was "
        "compiled into the binary. Below it, Server.cpp is the request router: it understands eleven "
        "routes, converts between JSON and the C++ structures, and decides which module should answer. "
        "The third layer holds the four work modules: NoteStore owns notes and search, FileIO reads "
        "and writes the .md files, PreviewEngine turns Markdown into HTML, and PdfExport drives the "
        "installed browser. The bottom layer is storage: notes.db for the index, notes/*.md for the "
        "notes themselves, and the PDF file that the browser writes."))
B(("p", "Splitting NoteStore from FileIO is deliberate. NoteStore is the only module that knows SQL; "
        "FileIO is the only module that knows the notes folder. When a note is saved, NoteStore "
        "writes the row and the search index and then asks FileIO to write the file, so the two "
        "representations are updated in one place. When the database is missing, NoteStore asks FileIO "
        "to list the folder instead, which is how the notes come back after a fresh clone of the "
        "repository."))

B(("h3", "3.2.3 Use Case Diagram"))
B(("figure", "fig-usecase.png", "Figure 3.2: Use Case Diagram", 5.6))
B(("p", "There is one actor, the user, and six use cases. Creating a note, opening or editing a "
        "note, renaming a note, deleting a note, searching notes and exporting a note to PDF. Rename "
        "is not a separate button: it is the ordinary save path with a changed title, which is why "
        "the file on disk is renamed as well as the row in the database."))
B(("bullets", [
    "Create: the user presses + New Note, types a title and body, and saves. A file name is derived "
    "from the title, made safe for Windows and made unique.",
    "Open or edit: the note list is filled from the database; selecting a note loads its body and "
    "renders the preview. Unsaved edits are protected by a confirmation.",
    "Rename: saving with a different title renames the Markdown file and keeps the content.",
    "Delete: the row, the search entry and the file are removed after a confirmation.",
    "Search: every keystroke queries the FTS5 index and replaces the list with the matches.",
    "Export: the note is rendered to HTML and printed to PDF, then offered as a download.",
]))

B(("h3", "3.2.4 Context Level Diagram"))
B(("figure", "fig-context.png", "Figure 3.3: Context Level Diagram (DFD-0)", 6.0))
B(("p", "At the context level the whole application is one process. The user sends commands and note "
        "text into the process and receives the note list, the preview and status messages back. The "
        "process reads and writes one store, which covers both notes.db and the notes folder. Nothing "
        "else is connected: there is no mail server, no cloud API and no second program except the "
        "browser that prints the PDF."))

B(("h3", "3.2.5 Data Flow Diagram"))
B(("figure", "fig-dfd.png", "Figure 3.4: Data Flow Diagram (Level 1)", 6.4))
B(("p", "The first level breaks the single process into four sub-processes."))
B(("bullets", [
    "1.0 Note manager: creates, updates and deletes notes. It writes the row and the search entry to "
    "D1 notes.db and the text to D2, and returns the note list and a status message to the user.",
    "2.0 Search: receives the words the user typed, reads the FTS5 index in D1, and returns the "
    "matching notes ordered by relevance.",
    "3.0 Preview: receives note text from 1.0 and converts it to HTML, which is sent to 4.0 or to "
    "the browser for display.",
    "4.0 PDF export: wraps the HTML in a printable page, hands it to the installed browser, and the "
    "browser writes the PDF into D2.",
]))

B(("h3", "3.2.6 Database Schema"))
B(("p", "The database is an index, not the master copy: the .md files are the master copy. Two "
        "tables are created on first start, and the schema is created with IF NOT EXISTS so that an "
        "existing database is never damaged."))
B(("table", "Table 3.2: The notes table",
   ["Column", "Type", "Meaning"],
   [
       ["id", "INTEGER PRIMARY KEY AUTOINCREMENT", "Identity of the note; used in every route."],
       ["title", "TEXT NOT NULL", "The title shown in the list and used to build the file name."],
       ["content", "TEXT NOT NULL", "The Markdown body, identical to the text in the .md file."],
       ["filepath", "TEXT NOT NULL", "File name inside notes/, for example Sorting_revision.md."],
       ["created_at", "TEXT NOT NULL", "Creation timestamp, written as YYYY-MM-DD HH:MM:SS."],
   ]))
B(("table", "Table 3.3: The notes_fts virtual table",
   ["Column", "Type", "Meaning"],
   [
       ["title", "FTS5 column", "Indexed copy of the title."],
       ["content", "FTS5 column", "Indexed copy of the body."],
       ["rowid", "content_rowid = id", "Links each index entry to the note row it describes."],
   ]))
B(("p", "Every insert, update and delete writes the notes table and the notes_fts table in the same "
        "function, so the index can never lag behind the data. The index is rebuilt from nothing "
        "when the database is recreated, because the importer walks the notes folder at startup and "
        "inserts any file the database does not know about."))

B(("h3", "3.2.7 Algorithms/Flowchart"))
B(("figure", "fig-flowchart.png", "Figure 3.5: Startup and request flowchart", 4.3))
B(("p", "Figure 3.5 is the algorithm that runs every time the program starts. It is also the order "
        "in which the modules are initialised, which is why it doubles as a map of main.cpp."))
B(("numbers", [
    "Parse the command line. --cli starts the terminal menu; anything else starts the web interface.",
    "Open notes.db, creating the notes and notes_fts tables if they do not exist.",
    "Walk notes/*.md. For every file whose name is not already in the database, insert a note, so a "
    "cloned repository opens with its sample notes instead of an empty list.",
    "Start the HTTP server on 127.0.0.1:8080 and open the page in the default browser.",
    "Wait for a request, route it, update the database and the file, and return JSON or HTML.",
    "Repeat from step 5 until the process is stopped.",
]))
B(("p", "Two smaller algorithms are worth recording. Search turns the typed text into an FTS5 query "
        "by keeping only letters, digits and spaces and appending a star to the last word, so that "
        "\"pointer\" finds \"Pointers\" and so that a stray quote cannot make the query fail. PDF "
        "export writes a temporary HTML file, finds msedge.exe or chrome.exe in the standard install "
        "locations or on the PATH, runs it with --headless --print-to-pdf, waits for the file to "
        "appear and to be non-empty, and then copies it to the download folder under the note title."))

# --------------------------------------------------------------------- 4
B(("chapter", "IMPLEMENTATION"))

B(("h2", "4.1 Interface/Front-End Design"))
B(("p", "The interface is one HTML page with embedded CSS and JavaScript, stored as a raw string in "
        "Server.cpp. It is not fetched from disk, so there is no missing-file class of bug and no build "
        "step: editing the string and rebuilding is the whole release process for the front end."))
B(("p", "The layout has three columns and a status bar. The left column holds the search box, the + "
        "New Note button and the note list. The middle column is the plain-text Markdown editor. The "
        "right column is the rendered preview, which updates as the user types. The status bar at the "
        "bottom reports what just happened: Ready, Opened: title, Saved, Exported file.pdf, or No "
        "matches while searching."))
B(("figure", "ui-main.jpg", "Figure 4.1: The main window with a note open", 6.0))
B(("p", "The colours follow a dark palette chosen for long reading sessions: a near-black background, "
        "a slightly lighter surface for panels, a muted border and an off-white text colour, with the "
        "accent used only for the active note and for headings in the preview. Contrast was checked "
        "by eye against the page background for body text and for the muted status line."))
B(("p", "Two front-end details were added after the first click-through test. The note list items are "
        "focusable and respond to Enter and Space, so the whole application can be used from the "
        "keyboard: Tab moves from the search box to the buttons and then down the list, and the "
        "focused item is outlined. The page also tracks whether the editor differs from the loaded "
        "note and asks for confirmation before switching notes or closing the tab, which prevents the "
        "most common way to lose work in a browser-based editor."))

B(("h2", "4.2 Back-End / Server Logic"))
B(("p", "Server.cpp registers the routes on one httplib::Server instance and starts it on the loopback "
        "interface. Each handler is small: read the parameters, call a module, build a JSON string "
        "with the two small helpers in SimpleJson.h, and set the status code. Errors are reported as a "
        "JSON object with an ok flag and a message, so the front end never has to parse an HTML error "
        "page."))
B(("table", "Table 4.1: HTTP routes",
   ["Method and path", "Purpose"],
   [
       ["GET /", "Returns the single page application."],
       ["GET /icon.svg", "Returns the favicon, which is also the icon of the executable."],
       ["GET /api/health", "Returns {\"status\":\"ok\"}; used to check that the server is alive."],
       ["GET /api/notes", "Lists every note, newest first."],
       ["GET /api/notes/{id}", "Returns one note with its title, body and file name."],
       ["POST /api/notes", "Creates a note from a JSON body and returns the new id."],
       ["PUT /api/notes/{id}", "Updates a note; a changed title renames the file."],
       ["DELETE /api/notes/{id}", "Deletes the row, the search entry and the file."],
       ["GET /api/search?q=", "Runs an FTS5 query and returns the matching notes."],
       ["POST /api/preview", "Renders a body of Markdown to HTML without saving."],
       ["GET /api/preview/{id}", "Renders a saved note to HTML."],
       ["GET /api/export/{id}", "Exports a note to PDF and returns the file name."],
       ["GET /download/{name}", "Serves the generated PDF file to the browser."],
   ]))
B(("p", "Three defensive decisions run through the back end. Every string that reaches the page is "
        "escaped, either by htmlEscape for preview HTML or by jsonEscape for JSON, so a note that "
        "contains a script tag is displayed as text and never executed. Every title is converted to a "
        "file name by makeFileName, which replaces the characters Windows forbids, keeps the name "
        "under eighty bytes without cutting a UTF-8 character in half, and then asks "
        "uniqueFileName for a free name, so two notes called the same thing get two files. Finally, "
        "the search text is sanitised before it is handed to FTS5, because FTS5 treats its input as "
        "query syntax and a stray quote would otherwise fail the statement."))

B(("h2", "4.3 Modules/Features"))
B(("table", "Table 4.2: Source files and their responsibilities",
   ["File", "Lines", "Responsibility"],
   [
       ["main.cpp", "23", "Reads the command line and starts the web interface or the terminal menu."],
       ["include/NoteStore.h, src/NoteStore.cpp", "319", "Database, notes, search index, file "
        "naming, and the startup import of existing .md files."],
       ["include/FileIO.h, src/FileIO.cpp", "40", "Reads and writes one Markdown file; creates the "
        "notes folder when missing."],
       ["include/PreviewEngine.h, src/PreviewEngine.cpp", "108", "Markdown to HTML conversion and "
        "HTML escaping."],
       ["include/PdfExport.h, src/PdfExport.cpp", "157", "Finds the browser, prints a temporary HTML "
        "page, waits for and copies the PDF."],
       ["include/Server.h, src/Server.cpp", "342", "The HTTP routes and the whole front end."],
       ["src/CLI.cpp", "207", "The eight-item terminal menu."],
       ["include/SimpleJson.h", "53", "Small JSON escape and field-extraction helpers."],
       ["tests/test_flow.cpp", "143", "The 14-check automated test suite."],
   ]))
B(("p", "The features that a user can see are the following."))
B(("bullets", [
    "Notes as files: every note is a .md file in notes/ whose name is derived from the title, so the "
    "folder can be copied, backed up or read in any editor.",
    "Instant search: results appear as the user types, matching any prefix of a word in the title or "
    "the body, ordered by FTS5 relevance.",
    "Live preview: headings, bold, italics, bullet lists and paragraphs are rendered while typing, "
    "inside lists as well as outside them.",
    "One-click PDF: the note is printed through the installed browser and offered as a download; a "
    "typical note takes about four seconds.",
    "Rename by editing the title, with the file on disk renamed to match.",
    "Recovery: if notes.db is deleted, the notes come back at the next start, without duplicates.",
    "Two front ends: the dark web interface, and a terminal menu for quick work.",
    "One-click start on Windows through run.bat, which finds the built executable and opens the app.",
]))
B(("table", "Table 4.3: Markdown supported by the preview engine",
   ["Syntax", "Result"],
   [
       ["# Heading, ## Heading, ### Heading", "Heading levels 1 to 3."],
       ["**bold**", "Strong text."],
       ["*italic*", "Emphasised text."],
       ["- item", "Bullet list; bold and italic also work inside a bullet."],
       ["blank line", "Ends the current list and starts a new paragraph."],
       ["anything else", "Ordinary paragraph text."],
   ]))
B(("p", "Testing is part of the implementation rather than an afterthought. test_flow.cpp drives the "
        "real modules, not mocks: it creates a note in a scratch database, reads the file back, "
        "searches for it, updates it, renames it, deletes it, checks that the file is gone, renders a "
        "script tag and a bullet list through the preview engine, tries titles that are illegal on "
        "Windows, creates two notes with the same title and one with a three-hundred-character title, "
        "and finally deletes the database and reopens it to prove that the files are re-imported "
        "exactly once. The suite cleans up after itself and prints a pass line for each check."))
B(("table", "Table 4.4: Automated test suite",
   ["#", "What is checked"],
   [
       ["1", "The database opens and the schema is created."],
       ["2", "A note is created and gets an id."],
       ["3", "A note is read back from the database and from disk."],
       ["4", "FTS5 search finds a keyword, a prefix of it, and ignores a broken query."],
       ["5", "A note is exported to a PDF file that exists and is non-empty."],
       ["6", "Updating a note re-indexes it; the old text no longer matches."],
       ["7", "Renaming a note changes the title and the file name and keeps the content."],
       ["8", "An empty title and an unknown id are rejected."],
       ["9", "Deleting a note removes the row and the file."],
       ["10", "JSON escapes and field extraction handle newlines, quotes and missing keys."],
       ["11", "Markdown renders, HTML is escaped, and bold works inside a bullet."],
       ["12", "Titles containing / : * ? still save and edit correctly."],
       ["13", "Duplicate and very long titles get separate, safe file names."],
       ["14", "Notes return after the database is deleted, without duplicates."],
   ]))

B(("h2", "4.4 Application States"))
B(("p", "The page is a small state machine. The editor is either clean or dirty, and the status bar "
        "always names the state the user is in, which removes most of the guesswork about whether "
        "work has been saved."))
B(("table", "Table 4.5: Interface states",
   ["State", "What the user sees", "How the program leaves it"],
   [
       ["Empty", "An empty list and the message that invites the first note.", "+ New Note, or any "
        "existing file in notes/."],
       ["Browsing", "A note is open and the status bar reads Opened: title.", "Selecting another "
        "note, or editing."],
       ["Dirty", "The editor differs from the saved note; the status bar reads Unsaved changes.",
        "Save, or confirm that the changes may be discarded."],
       ["Saving", "The Save button is pressed; the request is in flight.", "The status bar reads "
        "Saved, and the file name is reported if it changed."],
       ["Exporting", "The PDF request is running; the page waits.", "Exported file.pdf, with a link "
        "to the file."],
       ["Error", "A JSON message is shown in the status bar, for example Title required.",
        "Correcting the input and repeating the action."],
   ]))

B(("h2", "4.5 Search and PDF Export"))
B(("p", "These two features carry most of the engineering, so they are described separately."))
B(("figure", "ui-search.jpg", "Figure 4.2: Searching for \"pointer\" finds \"C++ Pointers\"", 6.0))
B(("p", "Search is fast because the work happens in an index rather than in a scan. notes_fts is an "
        "FTS5 virtual table over the title and the content of every note, keyed to the note id. A "
        "query joins the two tables and orders the matches by rank, which FTS5 computes from term "
        "frequency and inverse document frequency. The only transformation applied to the typed text "
        "is the sanitising described in Section 3.2.7, followed by a star on the last word. That star "
        "is what makes the search feel instant while typing: \"poi\", \"point\" and \"pointer\" all "
        "reach \"Pointers\". A query with no letters, such as a line of punctuation, returns no "
        "matches instead of an error."))
B(("p", "PDF export is a pipeline of five steps. PreviewEngine converts the Markdown to HTML and "
        "wraps it in a printable page with a title, a date line and the same dark palette. PdfExport "
        "writes that page to a temporary file whose path is converted to a file:/// URL, because "
        "Windows does not accept backslashes in a URL. It then locates msedge.exe or chrome.exe, "
        "first in the four standard install folders, then in the per-user install folders, then on "
        "the PATH, and runs it with --headless --disable-gpu --print-to-pdf. Because the browser is a "
        "separate process, the code polls for the output file until it exists and has a non-zero size, "
        "with a timeout so that a failure can be reported instead of hanging. Finally the file is "
        "renamed to the note title, and the route returns its name so the page can offer the "
        "download."))
B(("figure", "ui-export.jpg", "Figure 4.3: The status bar after a successful export", 6.0))

# --------------------------------------------------------------------- 5
B(("chapter", "USER MANUAL"))

B(("h2", "5.1 System Requirement"))

B(("h3", "5.1.1 Hardware Requirement"))
B(("table", "Table 5.1: Hardware requirements",
   ["Item", "Minimum", "Recommended"],
   [
       ["Processor", "Any 64-bit x86 processor", "Any dual-core processor from the last ten years"],
       ["Memory", "2 GB", "4 GB or more"],
       ["Disk", "50 MB for the project and its build output", "200 MB, to keep both compiler builds"],
       ["Display", "1024 x 700", "1366 x 768 or larger, for the three-column layout"],
       ["Input", "Keyboard and mouse or touchpad", "A second keyboard-free workflow is possible: the "
        "list is reachable with Tab, Enter and Space"],
   ]))

B(("h3", "5.1.2 Software Requirement"))
B(("table", "Table 5.2: Software requirements",
   ["Item", "Requirement"],
   [
       ["Operating system", "Windows 10 or 11 for the PDF export; the rest is portable C++."],
       ["Compiler", "MSVC 2019 or newer, or MinGW-w64 with GCC 11 or newer."],
       ["Build tool", "CMake 3.15 or newer."],
       ["Browser", "Microsoft Edge or Google Chrome, already installed on Windows, for PDF export."],
       ["Optional", "A second browser for the interface; any modern browser works."],
   ]))

B(("h2", "5.2 User Interfaces"))

B(("h3", "5.2.1 Starting the Program"))
B(("p", "On Windows, double-click run.bat in the project folder. The script looks for the built "
        "executable in build\\Release or build, starts it, and the browser opens on "
        "http://127.0.0.1:8080. If the project has not been built yet, the script prints the two "
        "commands that build it and stops, so the failure is readable instead of a missing-file "
        "dialog."))
B(("p", "The first screen shows the note list on the left, and the status bar reads Ready. On a fresh "
        "copy of the repository the six sample notes are already listed, because the program imports "
        "the Markdown files it finds in notes/ at every start."))
B(("figure", "ui-main.jpg", "Figure 5.1: The first screen, with the note list on the left", 6.0))

B(("h3", "5.2.2 Creating and Saving a Note"))
B(("numbers", [
    "Press + New Note. The editor is cleared and the status bar reads Unsaved changes.",
    "Type a title in the title field. The title also becomes the file name, so characters that "
    "Windows forbids are replaced automatically.",
    "Type the note in the middle column. The right column follows as you type.",
    "Press Save, or press Ctrl+S. The status bar confirms the save, and the note appears in the list "
    "under its new name.",
]))
B(("p", "If the title is left empty, the program refuses to save and the status bar reads Title "
        "required; nothing is written, so no untitled file is created by accident. Saving a note whose "
        "title was changed renames the Markdown file and keeps the body, which is how a note is "
        "renamed."))

B(("h3", "5.2.3 Live Preview"))
B(("figure", "ui-preview.jpg", "Figure 5.2: The preview updates while the note is being typed", 6.0))
B(("p", "The preview understands headings, bold, italic, bullet lists and paragraphs, and it applies "
        "bold and italic inside a bullet just as it does in a paragraph. It does not run anything that "
        "is typed: a note that contains an HTML tag shows the tag as text, which is what makes it safe "
        "to paste text from a web page into a note."))

B(("h3", "5.2.4 Searching Notes"))
B(("numbers", [
    "Click the search box at the top of the left column and type a few letters of a word.",
    "The list is replaced as you type, ordered by relevance. \"pointer\" finds the note called "
    "C++ Pointers even though the note says Pointers.",
    "Clear the box to return to the full list. If nothing matches, the list says No matches.",
]))
B(("figure", "ui-search.jpg", "Figure 5.3: A search that matches one note", 6.0))

B(("h3", "5.2.5 Exporting a Note to PDF"))
B(("numbers", [
    "Open the note you want to export.",
    "Press Export PDF in the top right corner.",
    "Wait about four seconds. The status bar reads Exported <title>.pdf and the browser offers the "
    "file, which is also saved next to the program.",
]))
B(("p", "The PDF contains the rendered note, not the raw Markdown, so headings and bullets appear "
        "formatted. The export needs Microsoft Edge or Google Chrome; if neither is found, the status "
        "bar reports that instead of failing silently."))
B(("figure", "ui-export.jpg", "Figure 5.4: The status bar after exporting a note", 6.0))

B(("h3", "5.2.6 Deleting, Renaming and Keyboard Use"))
B(("bullets", [
    "Delete: open the note, press Delete and confirm. The row, the search entry and the .md file are "
    "removed together.",
    "Rename: change the title and press Save. The list and the file name follow.",
    "Keyboard: Tab reaches the search box, the buttons and then the notes; Enter or Space opens the "
    "focused note; Ctrl+S saves.",
    "Unsaved work: switching notes or closing the tab with unsaved changes asks for confirmation "
    "first.",
]))

# --------------------------------------------------------------------- 6
B(("chapter", "CONCLUSION"))

B(("h2", "6.1 Conclusion"))
B(("p", "Mini-Obsidian meets the objectives set out in Section 1.2. It stores notes as plain Markdown "
        "files, searches them through SQLite FTS5, previews them while they are typed, exports them to "
        "PDF, and does all of that from a single 1.9 MB executable with two single-header "
        "dependencies. The project contains 15 source files and 1,406 lines of our own code, and the "
        "14-check test suite passes on both the MSVC and the MinGW builds."))
B(("p", "The most useful result is not a feature but a measurement: the same job that costs an "
        "Electron application hundreds of megabytes of memory is done here in a few tens of "
        "megabytes, because the interface is drawn by the browser the user already has open and the "
        "program only owns the data. The second useful result is the recovery path. Deleting notes.db "
        "and restarting the program brings every note back from the folder, with no duplicates, which "
        "was verified by the last test in the suite."))
B(("p", "Working on the project also produced three concrete engineering lessons. A single-header "
        "library is worth its weight when the build has to work on a computer without a package "
        "manager, which is exactly the situation here. Escaping has to be applied at the boundary, "
        "once, and in the right order, and a test that types a script tag into a note is the cheapest "
        "way to keep that honest. And a small confirmation dialog, plus a status line that always "
        "names the state, prevents more lost work than any autosave feature we could have added in "
        "the same time."))

B(("h2", "6.2 Limitations"))
B(("bullets", [
    "PDF export depends on Microsoft Edge or Google Chrome being installed, and the search paths "
    "cover Windows only.",
    "The Markdown subset is small: no tables, no links, no images, no code blocks and no nested "
    "lists.",
    "The application is single-user and local. There is no account, no sharing and no sync between "
    "machines.",
    "The server has no authentication. It listens on the loopback interface only, which is "
    "appropriate for one person on one computer but not for a shared machine.",
    "There is no version history inside a note, and no undo after a save overwrites the file.",
    "Search matches words and word prefixes, not fuzzy spellings or synonyms.",
]))

B(("h2", "6.3 Future Works"))
B(("bullets", [
    "Finish the Markdown subset with links, code blocks, tables and images, and keep the escaping "
    "tests ahead of each addition.",
    "Add tags and a tag filter next to the search box, using another FTS5 column.",
    "Add autosave with a short debounce, keeping the explicit Save button for people who prefer it.",
    "Support a light theme, and remember the choice.",
    "Replace the browser dependency for PDF export with a library such as wkhtmltopdf or a small "
    "PDF writer, so the feature works on Linux and macOS as well.",
    "Add an installer, and a CI job that publishes the executable as a release artefact.",
]))

# ------------------------------------------------------------------ references
B(("refs_title", "References"))
B(("ref", "[1] SQLite. \"SQLite FTS5 Extension.\" https://www.sqlite.org/fts5.html (accessed December 2026)."))
B(("ref", "[2] J. MacFarlane. \"CommonMark Spec.\" https://spec.commonmark.org (accessed December 2026)."))
B(("ref", "[3] Y. Nakamura. \"cpp-httplib: A C++11 header-only HTTP library.\" https://github.com/yhirose/cpp-httplib (accessed December 2026)."))
B(("ref", "[4] The Chromium Projects. \"Headless mode.\" https://chromium.googlesource.com/chromium/src/+/lkgr/headless/README.md (accessed December 2026)."))
B(("ref", "[5] Kitware. \"CMake Documentation.\" https://cmake.org/documentation/ (accessed December 2026)."))
B(("ref", "[6] Microsoft. \"C++ language reference.\" https://learn.microsoft.com/cpp/cpp/ (accessed December 2026)."))
B(("ref", "[7] Microsoft. \"Naming Files, Paths, and Namespaces.\" https://learn.microsoft.com/windows/win32/fileio/naming-a-file (accessed December 2026)."))
B(("ref", "[8] Open Worldwide Application Security Project. \"Cross Site Scripting Prevention Cheat Sheet.\" https://cheatsheetseries.owasp.org (accessed December 2026)."))

# ---------------------------------------------------------------- appendices
APPENDIX_A = ("Appendix A", "Source Code and Implementation Summary")
APPENDIX_A_FILES = [
    "main.cpp",
]
APPENDIX_A_SUMMARY = (
    "The project is written in modern C++17 and consists of 15 source files and 1,406 lines of our "
    "own code. The entry point is main.cpp, which parses the command line and starts the web "
    "interface or the terminal menu. The four work modules are NoteStore (database, search and "
    "recovery), FileIO (reads and writes .md files), PreviewEngine (Markdown to HTML with escaping) "
    "and PdfExport (drives the installed browser for PDF output). The HTTP router and the entire "
    "front end live in Server.cpp. The test suite in tests/test_flow.cpp exercises all 14 checks "
    "against the real modules. Third-party code is limited to two single-header libraries: "
    "cpp-httplib for HTTP and the SQLite amalgamation for the database. The build is a single "
    "CMakeLists.txt that targets both MSVC and MinGW, and the Windows executable embeds the "
    "application icon through a generated resource file."
)

