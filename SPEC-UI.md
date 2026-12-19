# Mini-Obsidian — UI Rebuild Spec

Status: complete
Owner: (you)
Last updated: phase 9 (all phases done)

---

## 0. Goal

Rebuild the front end so Mini-Obsidian feels like a real note app, not a demo page.
Keep the C++ backend. Keep it offline. Add no dependencies.

Measured against Obsidian, the current app is weaker in four places:

- The UI is one plain page: three panes, no chrome, no state.
- Nothing animates or reacts. Every click reloads a whole pane.
- Features that make a note app usable are missing: tabs, tags, search in the
  sidebar, a command palette, themes, templates.
- The HTML lives inside a C++ string literal, which already hit the compiler's
  16 KB string limit. Every UI change costs a full rebuild.

The last point is the root cause of the other three. Fix that first.

## 1. Constraints (non-negotiable)

| # | Constraint |
|---|---|
| C1 | No new dependencies. No npm, no CDN, no external JS or CSS. |
| C2 | Works with no internet on a fresh Windows PC. |
| C3 | The C++ backend stays. Routes may be added, not restructured. |
| C4 | Notes stay plain `.md`, one file per note, under `notes/`. |
| C5 | Runs from `run.bat` on Windows 10+. |
| C6 | Keep the existing colour hues. (Your call: "the current colours are good".) |

## 2. Architecture change (the important one)

Today: `Server.cpp` builds a ~30 KB HTML string with `R"MINIOBSIDIAN(...)"`,
split into three literals only to dodge compiler error C2026.

From now: the UI is real files on disk.

```
web/index.html      page skeleton
web/app.css         design system + layout
web/app.js          state, tabs, palette, sidebar, editor wiring
web/graph.js        canvas graph engine
```

The server serves them with one line — `svr.set_mount_point("/", "web")` — and
keeps every `/api/*` route exactly as it is. `getIndexHtml()` and the giant
string literal are deleted.

Why this is the right call:

- No more C2026. No more literal splitting tricks.
- UI edits no longer need a rebuild, only a browser refresh.
- `web/` sits next to `notes/`, so the zip-and-send story does not change.

Tradeoff, stated plainly: the exe is no longer self-contained. `web/` must be
shipped with it. `run.bat` already runs from the project root, so this works,
but it is a new thing to forget when copying the app.

## 3. Design system

### 3.1 Colour

Same hues as today, but re-ordered into one ramp. The current problems are
muddy, not wrong: `--bg` is blue-black, `--surface` is neutral black, `--editor`
is pure black. Three different blacks next to each other is what makes it look
unfinished. `--muted` (#5D597A) also fails contrast at 3.0:1 against the
background, so small text is hard to read.

Dark (default):

| Step | Token | Value | Use |
|---|---|---|---|
| 1 | `--bg` | `#050814` | app background |
| 2 | `--surface` | `#0A1020` | sidebar, rails, header |
| 3 | `--raised` | `#111A2E` | cards, tabs, popovers |
| 4 | `--border` | `#1E2942` | lines and outlines only |
| 5 | `--faint` | `#4A5375` | icons, dividers (never text) |
| 6 | `--muted` | `#767FA3` | secondary text — 5.1:1 |
| 7 | `--text` | `#E5E7EB` | primary text |
| 8 | `--accent` | `#7AA2F7` | links, focus, active — 7.9:1 |
| — | `--accent-soft` | `#A5B4FC` | hover |
| — | `--accent-wash` | `rgba(122,162,247,.14)` | selection, active row |

Light (theme switch):

| Token | Value |
|---|---|
| `--bg` | `#F7F8FB` |
| `--surface` | `#FFFFFF` |
| `--raised` | `#F0F2F7` |
| `--border` | `#DDE2EC` |
| `--faint` | `#98A0B8` |
| `--muted` | `#5B6480` (5.9:1) |
| `--text` | `#131A2B` |
| `--accent` | `#3B5BDB` (5.7:1) |

Themes are a `data-theme` attribute on `<html>`. All colours are variables, so
no component needs to know which theme is on.

### 3.2 Type

| Role | Stack | Size |
|---|---|---|
| UI | `system-ui, -apple-system, 'Segoe UI Variable', 'Segoe UI', Roboto, sans-serif` | 14px |
| Editor | `'Cascadia Mono','Cascadia Code',Consolas,'SF Mono',Menlo,monospace` | 14.5px / 1.65 |
| Reading (preview) | `Georgia,'Iowan Old Style','Palatino Linotype',Cambria,serif` | 16.5px / 1.72 |

The preview uses a serif on purpose: long-form reading in a proportional serif
is easier than monospace or a UI sans. Headings inside the preview stay in the
UI sans so the two never compete. Editor and preview are different tools; they
should not look the same.

### 3.3 Space, radius, motion

- Spacing scale: 4 / 8 / 12 / 16 / 24 / 32. No arbitrary values.
- Radii: 4 (inputs, buttons), 8 (panels), 12 (overlays).
- Motion: 120 ms for hover/press, 200 ms for panels, easing
  `cubic-bezier(.2,.8,.2,1)`.
- Reduced motion: system and app settings shorten animations to 1 ms.
- Motion rules followed: answer within 400 ms, never lock input, grow panels
  from the click origin, ease both ends.
- Startup: show the workspace immediately while local notes load. When the
  restored note is ready, briefly draw its real sidebar marker and tab accent;
  skip this cue when reduced motion is active. Never hold the workspace open
  for animation.

### 3.4 Layout

```
┌──────────────────────────────────────────────────────────────┐
│ header  48px   mark · note title · search · graph · theme     │
├──────────┬───────────────────────────────────┬───────────────┤
│ sidebar  │ tab strip            36px         │ right rail    │
│ 268px    ├────────────────┬──────────────────┤ 240px         │
│          │ editor (mono)  │ preview (serif)  │ outline       │
│ tree     │                │                  │ backlinks     │
│ tags     │                │                  │ links out     │
│ recent   │                │                  │               │
├──────────┴────────────────┴──────────────────┴───────────────┤
│ status  28px   words · chars · saved · theme · shortcut hint  │
└──────────────────────────────────────────────────────────────┘
```

Sidebar and right rail collapse (buttons in the header), and the rail collapses
on its own below 1100px. Below 800px the preview stacks under the editor
instead of sitting beside it.

---

## 4. Features

Each item lists what it does and how we know it is finished.

### F1 — Live split preview

- Renders as you type, 120 ms after the last keystroke, using `/api/preview`.
- Scroll position is preserved as a ratio, so the preview does not jump to the
  top on every keystroke.
- Preview scroll stays in sync with the editor while reading.
- Clicking a word in the preview moves the editor caret to that source line.
  The engine already emits block-level HTML, so each block gets
  `data-line="N"`; the click handler maps back through the text.
- `[[links]]` still navigate; unresolved links render dimmed and do nothing.

Done when: typing 200 characters never flickers or scroll-jumps, preview
matches the saved version byte-for-byte, and click-to-line lands within one
line.

### F2 — Tags and folder tree

- Sidebar shows a tree of folders, then a tag list, then recent notes.
- A `#tag` anywhere in a note's text is a tag. No schema change; tags are
  derived when the note list is built.
- Clicking a tag filters the note list. Clicking a folder expands/collapses.
- Notes inside `notes/sub/` appear under a group named `sub`. One nesting level
  is supported. Deeper nesting is flattened into the top group.
- Tag counts shown as `#idea 4`.

Done when: `notes/Daily/` shows as a folder group, a note with `#idea`
appears when `#idea` is clicked, and clearing the filter restores the full list.

Deliberate limit (marked in code): folders are read from disk, not created or
renamed in the UI. Folder management is not part of this pass.

### F3 — Command palette

- `Ctrl+K` or `/` from anywhere opens a centred panel with a search box.
- Fuzzy match over: note titles, and actions (`New note`, `Open graph`,
  `Toggle theme`, `Export PDF`, `Daily note`, `Settings`, `Close tab`).
- Arrow keys move, `Enter` runs, `Esc` closes.
- Shows the matched characters in bold inside the label.
- Recent items appear first when the query is empty.
- Panel grows from the cursor position, not a fixed corner.

Done when: `Ctrl+K`, type 3 letters of a note title, `Enter` opens that note in
under 80 ms, and the same works with the keyboard only.

### F4 — Tabs and history

- Tab strip shows every open note with a dirty dot and a close button.
- `Ctrl+T` new, `Ctrl+W` close, `Ctrl+Tab` next, `Ctrl+1..9` jump.
- `Alt+Left` / `Alt+Right` walk a per-session history stack.
- Closing a dirty tab asks first. Closing the last tab shows an empty state.
- Tab state (which notes, which one is active) survives a page reload through
  `localStorage`; note content does not.

Done when: open three notes, reload the page, and the same three tabs come back
with the same active one.

### F5 — Themes and settings

- `Ctrl+,` opens a settings panel: theme (dark / light / system), editor font
  size, editor width (narrow / normal / wide), preview font size, tab size.
- Saved to `localStorage`, applied on first paint with no flash of the wrong
  theme (a tiny inline script sets `data-theme` before the stylesheet loads).
- `system` follows `prefers-color-scheme` and updates live.

Done when: switching to light and reloading keeps light, with no white flash in
dark mode and no dark flash in light mode.

### F6 — Export

- `Ctrl+E` exports the current note.
- Formats: **PDF** (existing `/api/export`), **HTML** (new, standalone file with
  inline CSS and no external references), and **Markdown copy to clipboard**.
- Export opens a small menu showing all three; the PDF path keeps working.
- HTML export uses the same preview renderer, so links and code blocks match
  what was on screen.

DOCX is **not** in this pass. Writing a real `.docx` without a dependency means
hand-writing a ZIP container and OOXML; that is roughly 200 lines of C++ for one
export format. Say the word and it becomes its own phase. Recommendation: ship
HTML and PDF first, since Word opens a well-made HTML file anyway.

Done when: an exported HTML file opens correctly with no network and contains
the note's wiki-links as plain text.

### F7 — Daily notes and templates

- Header button and palette action create `notes/Daily/YYYY-MM-DD.md` if it does
  not exist, then open it.
- Templates live in `templates/*.md`. `New from template` lists them.
- Template placeholders: `{{title}}`, `{{date}}`, `{{time}}`.
- If `templates/` is empty, the button is hidden rather than showing a dead menu.

Done when: the daily button twice on the same day opens the same note instead of
creating a second one.

### F8 — Canvas graph

Replaces the SVG graph with a canvas engine.

- Canvas 2D, `requestAnimationFrame` loop, real physics: pairwise repulsion,
  spring attraction along links, velocity damping, weak centring.
- Repulsion uses a spatial hash so 500 notes still run at 60 fps.
- Nodes: radius from link count, radial fill, accent stroke, soft glow.
- Labels: drawn with a 1 px background halo so they stay readable over edges.
  Label appears when the node is big enough or hovered or zoomed in.
- Links: slightly curved, arrowheads when a link is directed, brighter when
  part of the hovered node's neighbourhood.
- Hover: neighbourhood highlights, everything else drops to 15 %.
- Zoom at cursor with the wheel, pan by dragging empty space, drag a node to
  pin it (pinned nodes show a ring), double-click a node to open it.
- Filter box dims non-matching nodes.
- "Re-layout" button, and a live count of notes and links.
- Respects `prefers-reduced-motion` by settling instantly with no ambient drift.

Done when: opening the graph shows a clearly readable layout within one second,
hovering a note dims the rest, dragging a node keeps it where it is dropped, and
the canvas matches the current theme's colours.

### F9 — Shell details that make it feel finished

- Header: app mark, current note title as a breadcrumb, search box, graph,
  theme toggle, settings, sidebar toggle.
- Sidebar search filters as you type and highlights the matched substring.
- Empty states: no notes, no search results, no backlinks, no open tab. Each
  says what to do next instead of being blank.
- Status bar: word count, character count, saved/unsaved, current theme, and the
  `Ctrl+K` hint.
- Keyboard map shown in settings so nothing is hidden.
- Focus rings are visible on every interactive element. Tab order follows the
  visual order. Escape closes any overlay.
- Errors (server down, save failed, export failed) surface as a toast, not a
  silent no-op.

---

## 5. Backend changes (small, additive)

| Route | Change | Why |
|---|---|---|
| `/` + `/app.css` + `/app.js` | served from `web/` via `set_mount_point` | remove the HTML string |
| `GET /api/notes` | add `filePath`, `tags`, `wordCount` per note | tree, tags, counts |
| `GET /api/tags` | new: `[{tag,count}]` | tag list |
| `GET /api/notes?tag=` | filter by tag | tag click |
| `GET /api/preview` / `POST /api/preview` | blocks carry `data-line` | click-to-line |
| `GET /api/templates` | new: list `templates/*.md` | F7 |
| `POST /api/daily` | new: create-or-open today's note | F7 |
| `GET /api/export/:id/html` | new: standalone HTML file | F6 |
| `GET /api/notes`, `/api/search` | include `filePath` for folder grouping | F2 |
| `delete importNotes` | walk `notes/` recursively, keep relative paths | F2 |

`NoteStore` gains: `listTags()`, `getNoteByFilePath()`, `createDailyNote()`.
Import becomes recursive. Nothing else moves.

## 6. Files

```
web/index.html          new
web/app.css             new
web/app.js              new
web/graph.js            new
src/Server.cpp          delete getIndexHtml(), add mount point + 4 routes
src/NoteStore.cpp       recursive import, listTags, daily note
include/NoteStore.h     matching declarations
src/PreviewEngine.cpp   data-line on top-level blocks
templates/              new dir, 2 starter templates
notes/Daily/            new dir, created on first use
run_tests.cpp           tests for tags, recursive import, daily, html export
```

## 7. Phases

Each phase ends with a clean build, all tests passing, and the app opened once
by hand.

- [x] **P0 Foundation** — `web/` extraction, static serving, tokens, shell,
      header/sidebar/rails/status, empty states.
- [x] **P1 Live preview** — debounce, scroll ratio, scroll sync, click-to-line.
- [x] **P2 Tags + tree** — recursive import, `/api/tags`, folder groups, tag
      filter, search highlight.
- [x] **P3 Command palette** — fuzzy matcher, actions, keyboard.
- [x] **P4 Tabs + history** — tab strip, shortcuts, history stack, persistence.
- [x] **P5 Themes + settings** — light ramp, settings panel, no-flash boot.
- [x] **P6 Canvas graph** — physics engine, spatial hash, interactions.
- [x] **P7 Daily + templates** — daily route, template listing, placeholders.
- [x] **P8 Export** — HTML export, export menu, clipboard.
- [x] **P9 Hardening** — a11y pass, reduced motion, error toasts, README update,
      final test run and manual walkthrough.

## 8. Test plan

Automated (added to `run_tests.cpp`):

1. Tag extraction finds `#tag` but not `#` inside code spans or URLs.
2. Recursive import picks up `notes/sub/x.md` with `filePath = "sub/x.md"`.
3. Daily note route is idempotent for the same date.
4. HTML export contains no `<script>` and no absolute URLs.
5. Preview emits `data-line` on every top-level block.
6. Existing 16 tests keep passing.

Manual, after each phase:

- Open app, create a note with links and a tag, reload.
- Keyboard-only pass: `Ctrl+K` → open note → `Ctrl+W` → `Ctrl+,` → `Esc`.
- Theme switch in both directions, then reload.
- Graph: hover, drag, zoom, filter, double-click.
- Window at 1400 / 1100 / 800 px wide.
- `prefers-reduced-motion` on, and the app still usable.

## 9. Risks

| Risk | Mitigation |
|---|---|
| `web/` missing when zipped | README + a clear error page if the mount point is empty; also stays next to `notes/` which people already copy |
| Light theme ships half-done | Every colour is a token; the token test is a visual check of 12 surfaces |
| Canvas graph is a rabbit hole | Time-boxed to P6; if physics fights back, ship a static settled layout with zoom/pan first, then add the loop |
| Regressions while the UI is rewritten | Backend untouched except additive routes; the 16 existing tests stay green every phase |
| Fonts missing on another PC | All stacks end in a generic family; Cascadia/Georgia exist on stock Windows |

## 10. What this pass does not do

- No plugins, no sync, no mobile app, no collaboration.
- No folder create/rename in the UI.
- No DOCX export (see F6).
- No markdown editor WYSIWYG mode (typing stays plain text, preview is live).
