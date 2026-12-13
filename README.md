<p align="center">
  <img src="docs/icon.png" alt="Mini-Obsidian icon" width="128">
</p>

<h1 align="center">Mini-Obsidian</h1>

<p align="center">
  A lightweight Markdown note app with instant full-text search, live preview
  and one-click PDF export, written in modern C++.
</p>

<p align="center">
  <img src="https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&amp;logoColor=white" alt="C++17">
  <img src="https://img.shields.io/badge/tests-16%20passing-2ea44f" alt="16 tests passing">
  <img src="https://img.shields.io/badge/platform-Windows-0078D6" alt="Windows">
</p>

<p align="center">
  <a href="docs/media/mini-obsidian-demo.mp4">
    <img src="docs/media/mini-obsidian-demo.gif" alt="15-second Mini-Obsidian demo" width="760">
  </a>
  <br>
  <sub><b>15-second demo</b> · click the film to watch it with sound</sub>
</p>

Mini-Obsidian is a fast, local-first note app built to solve the memory-heavy problems of Electron-based apps (like Obsidian, Notion and Joplin). It stores every note as a plain `.md` file on disk, indexes them with SQLite FTS5 for instant search, shows a dark preview while you type, and exports notes straight to PDF.

<p align="center">
  <img src="docs/screenshot.jpg" alt="Mini-Obsidian running in the browser" width="900">
</p>

---

## Key Features

- **Two ways to use it:** a dark web app in your browser (default) and a terminal menu for quick work (`--cli`).
- **Live Markdown preview:** the right-hand pane updates as you type, with headings, bold, italics and bullet lists.
- **Local-first and private:** notes are plain `.md` files in the `notes/` folder. No cloud, no accounts, no internet needed.
- **Instant full-text search (SQLite FTS5):** searches titles and bodies in milliseconds.
- **One-click PDF export:** generates a print-ready PDF and downloads it.
- **Safe by default:** note text is shown as text, never executed as HTML.
- **Automated QA:** a 14-check integration test suite covers the whole `create -> read -> search -> update -> rename -> export -> delete` lifecycle.
- **Hard to lose notes:** every note is saved as a `.md` file, and the app rebuilds its list from those files if the database is ever missing.

---

## Quick Start (Windows)

1. Double-click **`run.bat`**.
2. The first run builds the app (a few minutes). After that it starts instantly.
3. Your browser opens at <http://127.0.0.1:8080>.
4. Write notes in the left pane and watch the preview on the right. `Ctrl + S` saves.

To stop the app, close the minimised **"Mini-Obsidian server"** window.

### Manual build

```bash
cmake -B build -S .
cmake --build build --config Release
./build/Release/mini_obsidian.exe          # web app
./build/Release/mini_obsidian.exe --cli    # terminal menu
./build/Release/run_tests.exe              # test suite
```

The app listens on `127.0.0.1` only, so other computers cannot reach it.

---

## How It Works

```
Browser  --HTTP-->  Server.cpp (cpp-httplib)  -->  NoteStore (SQLite + FTS5)
                                                     |
                                                     -->  FileIO  (notes/*.md)
                                                     -->  PreviewEngine (Markdown -> HTML)
                                                     -->  PdfExport (headless browser print)
```

`Server.cpp` embeds the whole web page as one string, so there is no Node, no bundler and no second process to install.

| Endpoint | Purpose |
|---|---|
| `GET /api/notes` | list notes |
| `GET /api/notes/<id>` | read one note |
| `POST /api/notes` | create a note |
| `PUT /api/notes/<id>` | update title and content |
| `DELETE /api/notes/<id>` | delete a note |
| `GET /api/search?q=` | FTS5 search |
| `POST /api/preview` | render unsaved editor text to HTML |
| `GET /api/preview/<id>` | render a saved note to HTML |
| `GET /api/export/<id>` | build a PDF, return its filename |
| `GET /download/<file>` | download the generated PDF |

---

## Project Structure

```
Mini-Obsidian/
├── include/                # Header contracts (API blueprints)
│   ├── FileIO.h            # Raw disk file operations (.md files)
│   ├── NoteStore.h         # Note model and SQLite manager
│   ├── PreviewEngine.h     # Markdown parser and HTML generator
│   ├── PdfExport.h         # Headless PDF export
│   ├── CLI.h               # Terminal interface
│   ├── Server.h            # Web server
│   ├── SimpleJson.h        # Tiny JSON encode/decode helpers
│   ├── httplib.h           # cpp-httplib (single header)
│   └── sqlite3.h           # Embedded database header
├── src/                    # Implementation files
│   ├── FileIO.cpp
│   ├── NoteStore.cpp
│   ├── PreviewEngine.cpp
│   ├── PdfExport.cpp
│   ├── CLI.cpp
│   ├── Server.cpp          # Routes + embedded HTML/CSS/JS
│   └── sqlite3.c
├── tests/test_flow.cpp     # Automated test suite
├── notes/                  # Your Markdown files live here
├── docs/
│   ├── screenshot.jpg      # Screenshot used above
│   ├── icon.svg            # App icon (served as the browser tab icon)
│   ├── icon.png            # 512x512 icon, rendered with PhotoCraft
│   └── media/
│       ├── mini-obsidian-demo.gif  # Demo film, plays in this README
│       └── mini-obsidian-demo.mp4  # The same film with sound
├── resources/
│   ├── app.ico             # Windows icon for the .exe (16 to 256 px)
│   └── app.rc.in           # Tells the Windows build to embed that icon
├── DEMO.md                 # Five-minute demo script
├── run.bat                 # One-click start (Windows)
├── CMakeLists.txt          # Cross-platform build recipe
└── README.md
```

---

## Test Results

The suite runs 14 checks and prints its own report:

```text
========================================
  RUNNING MINI-OBSIDIAN TEST SUITE
========================================
[PASS] 1. Database initialized successfully
[PASS] 2. Create Note (Generated ID: 1)
[PASS] 3. Read Note from disk & database
[PASS] 4. FTS5 Full-Text Search ('QuickSort' found instantly)
[PASS] 5. Export Note to PDF ('test_output.pdf' generated)
[PASS] 6. Update Note (title + content + FTS5 re-index)
[PASS] 7. Rename Note (title + filename, content preserved)
[PASS] 8. Update validation (empty title / unknown id)
[PASS] 9. Delete Note & cleanup verified
[PASS] 10. JSON string decode (\n, \", missing key)
[PASS] 11. Markdown renders and HTML is escaped
[PASS] 12. Titles with / : * ? keep saving and editing
[PASS] 13. Duplicate and very long titles get safe files
[PASS] 14. Note files return after database loss, without duplicates
========================================
  ALL TESTS PASSED! (100% SUCCESS)
========================================
```

---

## Authors

- **FJS03** *Data Layer, Core Architecture, FTS5 Search & PDF Export*

The app icon is original vector artwork, rendered to `docs/icon.png` with [PhotoCraft](https://github.com/storytold/photocraft)'s headless CLI. The server serves `docs/icon.svg` as the browser tab icon, so it stays sharp at every size.

---

## License

Copyright (c) 2026 FJS03. All Rights Reserved.
Usage and distribution require prior written permission from the authors. See [LICENSE](LICENSE) for details.
