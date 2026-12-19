<p align="center">
  <img src="docs/icon.png" alt="Mini-Obsidian icon" width="128">
</p>

<h1 align="center">Mini-Obsidian</h1>

<p align="center">
  A lightweight Markdown note app with instant full-text search, live preview,
  themes, daily notes, and one-click PDF/HTML export, written in modern C++.
</p>

<p align="center">
  <img src="https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&amp;logoColor=white" alt="C++17">
  <img src="https://img.shields.io/badge/tests-20%20passing-2ea44f" alt="20 tests passing">
  <img src="https://img.shields.io/badge/platform-Windows-0078D6" alt="Windows">
</p>

<p align="center">
  <a href="docs/media/mini-obsidian-demo.mp4">
    <img src="docs/media/mini-obsidian-demo.gif" alt="15-second Mini-Obsidian demo" width="760">
  </a>
  <br>
  <sub><b>15-second demo</b> · click the film to watch it with sound</sub>
</p>

Mini-Obsidian is a fast, local-first note app built to solve the memory-heavy problems of Electron-based apps (like Obsidian, Notion and Joplin). It stores every note as a plain `.md` file on disk, indexes them with SQLite FTS5 for instant search, shows a live preview while you type, and exports notes straight to PDF or HTML.

<p align="center">
  <img src="docs/screenshot.jpg" alt="Mini-Obsidian running in the browser" width="900">
</p>

---

## Key Features

- **Formatted writing by default:** buttons for bold, headings, lists and tick boxes — no symbols to remember. One click switches to plain text.
- **Live Markdown preview:** the right-hand pane updates as you type, with headings, bold, italics, code blocks, tables, task lists, blockquotes, and `#tag` chips.
- **Local-first and private:** notes are plain `.md` files in the `notes/` folder. No cloud, no accounts, no internet needed.
- **Instant full-text search (SQLite FTS5):** searches titles and bodies in milliseconds.
- **Themes & appearance:** 31 built-in palettes (OpenCode themes + Classic), light/dark/system switching, per-font controls (UI, editor, reading), zoom, and reduced-motion — all persisted with no flash on load.
- **Daily notes & templates:** `Ctrl+K → Daily note` opens today's `notes/Daily/YYYY-MM-DD.md`; `New from template` picks from `templates/*.md` with `{{title}}`, `{{date}}`, `{{time}}` placeholders.
- **Tabs & history:** `Ctrl+T` new, `Ctrl+W` close, `Ctrl+Tab` next, `Ctrl+1..9` jump, `Alt+←/→` back/forward. Tab state survives reload.
- **Command palette:** `Ctrl+K` or `/` opens fuzzy search over notes and actions (New, Graph, Export, Daily, Settings, Toggle theme, Close tab).
- **Canvas graph:** `Ctrl+G` opens a physics-based graph (repulsion, springs, spatial hash) with hover highlight, drag-to-pin, zoom/pan, filter, and double-click to open.
- **Tags & folder tree:** `#tag` anywhere in a note auto-indexes. Sidebar shows folders (from `notes/`), tags with counts, and recent notes. Click a tag to filter.
- **Export:** `Ctrl+E` → PDF (print-ready), HTML (standalone, offline, no scripts), or Markdown (clipboard).
- **Help & onboarding:** `F1` or `Ctrl+/` opens a complete guide; first run shows a welcome card plus a four-step tour (replay it from `Ctrl+K` → "Show the quick tour").
- **Safe by default:** note text is shown as text, never executed as HTML. All links sanitised.
- **Automated QA:** 20 integration tests cover the full `create → read → search → update → rename → export → delete` lifecycle plus tags, daily notes, `data-line` anchors, and import idempotency.
- **Hard to lose notes:** every note is a `.md` file; the app rebuilds from disk if the database is missing.

---

## Quick Start (Windows)

**No-build install (for users):** run **`dist\MiniObsidian-Setup.exe`**. It installs for the
current Windows user (no admin prompt), adds a desktop and Start-menu entry, and appears in
Settings → Apps → Installed apps for uninstalling. Uninstalling copies your notes to
`Documents\Mini-Obsidian Notes` first. Build it again with `installer\build_installer.bat`.

**For developers:**

1. Double-click **`run.bat`**.
2. The first run builds the app (a few minutes). After that it starts instantly.
3. Mini-Obsidian opens in a normal browser window (Zen if installed, then Chrome, then Edge), with its address bar and tabs visible.
4. Leave the minimized **"Mini-Obsidian server"** window running while you work. Closing it stops the app.
5. Write notes in the editor and watch the preview on the right. `Ctrl + S` saves immediately.

### Manual build

```bash
cmake -B build -S .
cmake --build build --config Release
./build/Release/mini_obsidian.exe          # web app
./build/Release/mini_obsidian.exe --cli    # terminal menu
./build/Release/run_tests.exe              # test suite (19 tests)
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

The UI lives in `web/` (HTML/CSS/JS) and is served statically, so UI changes only need a browser refresh — no recompile.

| Endpoint | Purpose |
|---|---|
| `GET /api/notes` | list notes (with `filePath`, `tags`, `wordCount`) |
| `GET /api/notes/<id>` | read one note |
| `POST /api/notes` | create a note |
| `PUT /api/notes/<id>` | update title and content |
| `DELETE /api/notes/<id>` | delete a note |
| `GET /api/search?q=` | FTS5 search |
| `GET /api/tags` | list tags with counts |
| `GET /api/notes?tag=` | filter notes by tag |
| `POST /api/preview` | render unsaved editor text to HTML |
| `GET /api/preview/<id>` | render a saved note to HTML |
| `GET /api/export/<id>` | build a PDF, return its filename |
| `GET /api/export/<id>/html` | build standalone HTML file |
| `GET /api/templates` | list `templates/*.md` |
| `POST /api/daily` | create-or-open today's daily note |
| `GET /download/<file>` | download generated PDF/HTML |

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
│   ├── Server.cpp          # Routes + static mount point (web/)
│   └── sqlite3.c
├── tests/test_flow.cpp     # Automated test suite (19 tests)
├── web/                    # Frontend (served statically)
│   ├── index.html          # Page skeleton + overlays (settings, help, welcome, palette, export, graph)
│   ├── app.css             # Design system + layout + theme tokens
│   ├── app.js              # State, tabs, palette, sidebar, editor wiring, themes, help
│   ├── graph.js            # Canvas graph engine (physics, spatial hash)
│   └── themes.js           # 31 theme palettes (dark + light each)
├── notes/                  # Your Markdown files live here (one .md per note)
│   └── Daily/              # Daily notes (YYYY-MM-DD.md)
├── templates/              # Starter templates (*.md with {{title}}, {{date}}, {{time}})
├── docs/
│   ├── screenshot.jpg      # Screenshot used above
│   ├── icon.svg            # App icon (served as the browser tab icon)
│   ├── icon.png            # 512x512 icon
│   └── media/
│       ├── mini-obsidian-demo.gif  # Demo film, plays in this README
│       └── mini-obsidian-demo.mp4  # The same film with sound
├── resources/
│   ├── app.ico             # Windows icon for the .exe (16 to 256 px)
│   └── app.rc.in           # Tells the Windows build to embed that icon
├── DEMO.md                 # Five-minute demo script
├── run.bat                 # One-click start (Windows)
├── CMakeLists.txt          # Cross-platform build recipe
├── SPEC-UI.md              # UI rebuild specification (phases P0–P9)
└── README.md
```

---

## Test Results

The suite runs 20 checks and prints its own report:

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
[PASS] 15. Wiki links stored and backlinks resolved
[PASS] 16. Preview renders [[links]] as anchors
[PASS] 17. Daily notes are idempotent (same day returns same id)
[PASS] 18. extractTags guards code fences and returns unique #tags
[PASS] 19. Preview blocks carry data-line anchors
[PASS] 14. Note files return after database loss, without duplicates
[PASS] 14b. Recursive import picks up subfolder notes (filePath = "sub/x.md")
========================================
  ALL TESTS PASSED! (100% SUCCESS)
========================================
```

---

## Keyboard Shortcuts

| Shortcut | Action |
|---|---|
| `Ctrl + K` / `/` | Command palette |
| `Ctrl + T` | New note |
| `Ctrl + S` | Save now |
| `Ctrl + W` | Close tab |
| `Ctrl + Tab` | Next tab |
| `Ctrl + 1..9` | Jump to tab |
| `Ctrl + G` | Graph view |
| `Ctrl + E` | Export menu |
| `Ctrl + B` | Toggle sidebar |
| `Ctrl + P` | Toggle preview |
| `Ctrl + ,` | Appearance settings |
| `F1` / `Ctrl + /` | Help |
| `Alt + ←` / `Alt + →` | Back / forward through notes |
| `Esc` | Close overlay |

---

## Authors

- **FJS03** *Data Layer, Core Architecture, FTS5 Search & PDF Export, Frontend Rebuild & Theme System*

The app icon is original vector artwork, rendered to `docs/icon.png` with [PhotoCraft](https://github.com/storytold/photocraft)'s headless CLI. The server serves `docs/icon.svg` as the browser tab icon, so it stays sharp at every size.

---

## License

Copyright (c) 2026 FJS03. All Rights Reserved.
Usage and distribution require prior written permission from the authors. See [LICENSE](LICENSE) for details.
