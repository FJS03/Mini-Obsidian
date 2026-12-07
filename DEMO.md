# Demo script for 9 December

Total time: about 5 minutes. Everything runs offline on this laptop.

## Before you start (do this 10 minutes early)

1. Double-click **`run.bat`** in the project folder.
2. Wait for your browser to open on <http://127.0.0.1:8080>.
3. The sidebar should list the sample notes that ship with the project.

If the browser does not open, type `http://127.0.0.1:8080` into the address bar.
When you finish, close the small **"Mini-Obsidian server"** window.

---

## Step 1 — Show the app (30 seconds)

> "This is Mini-Obsidian. It runs as a small local program written in C++, and the
> page in the browser is the interface. There is no internet and no account. The
> notes in the sidebar are plain text files in the `notes` folder — the app reads
> them when it starts, so my notes are never trapped inside the program."

Point at the two panes: editor on the left, preview on the right. Click
**C++ Cheatsheet** to show a note loading with its formatted preview.

## Step 2 — Write a note (60 seconds)

1. Click **+ New Note**.
2. Type the title: `Sorting revision`.
3. Type in the left pane:

```
# Sorting revision
QuickSort is **fast** on average.
- pick a pivot
- partition
- recurse
```

> "The right side updates while I type. That is my Markdown being converted to
> HTML by my own small converter, not by a library."

## Step 3 — Save and prove it is a real file (40 seconds)

1. Press **Ctrl + S**. The bottom bar says "Saved".
2. Open the `notes` folder in File Explorer and show `Sorting_revision.md`.

> "The database holds the search index, but the note itself is this text file.
> If the program disappeared tomorrow, my notes would still be here."

## Step 4 — Search (30 seconds)

1. Type `pivot` in the search box.

> "This uses SQLite's full-text index, the same engine that powers big apps.
> It searches titles and bodies in milliseconds, even with thousands of notes."

Clear the search box afterwards.

## Step 5 — Save it as a PDF (60 seconds)

1. Click **Export PDF**.
2. Open the downloaded PDF from the browser's download bar.

> "The app builds an HTML page, prints it with a headless browser, and gives me a
> PDF. This is what I use to hand in homework."

## Step 6 — Clean up (30 seconds)

1. Click the note in the sidebar.
2. Click **Delete** and confirm.

> "Deleting removes the database row, the search index entry and the file on disk,
> so nothing is left behind."

---

## If something goes wrong

| Problem | What to do |
|---|---|
| Page will not load | Make sure the "Mini-Obsidian server" window is still open. |
| Port already in use | Close the old server window, then run `run.bat` again. |
| PDF does not appear | It may be blocked by the browser's download bar — check the downloads icon. |
| You typed something wrong | `Ctrl + Z` in the editor, then `Ctrl + S`. |

## Short answers for questions

- **Why C++?** Speed and a small memory footprint. Comparable apps ship a whole
  browser engine; this one starts instantly and uses a few megabytes.
- **Where is the data?** `notes.db` for the search index and settings, `notes/*.md`
  for the notes themselves.
- **Is it safe?** It only listens on `127.0.0.1`, so other machines cannot reach it.
  Note text is escaped before it reaches the page, so a note cannot run code.
- **What would you add next?** Tags, a live file watcher, and a real desktop window.
