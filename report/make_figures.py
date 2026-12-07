"""Draws the five report diagrams as PNG files."""
import os
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import (FancyBboxPatch, FancyArrowPatch, Ellipse,
                                Rectangle, Circle)

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "assets")
os.makedirs(OUT, exist_ok=True)

INK = "#1f2328"
FILL = "#eef2f7"
ACCENT = "#dbe6f3"
LINE = "#5b6b7c"
LBL = 7.6


def box(ax, x, y, w, h, text, size=9, fill=FILL, weight="normal", rounded=True):
    style = "round,pad=0.02,rounding_size=0.08" if rounded else "square,pad=0.02"
    ax.add_patch(FancyBboxPatch((x, y), w, h, boxstyle=style,
                                linewidth=1.0, edgecolor=LINE, facecolor=fill))
    ax.text(x + w / 2, y + h / 2, text, ha="center", va="center",
            fontsize=size, color=INK, fontweight=weight, linespacing=1.35)


def arrow(ax, p1, p2, text=None, rad=0.0, size=LBL, ty=0.07, tx=0.0):
    ax.add_patch(FancyArrowPatch(p1, p2, arrowstyle="-|>", mutation_scale=11,
                                 linewidth=1.0, color=LINE, shrinkA=1, shrinkB=1,
                                 connectionstyle=f"arc3,rad={rad}"))
    if text:
        mx, my = (p1[0] + p2[0]) / 2 + tx, (p1[1] + p2[1]) / 2 + ty
        ax.text(mx, my, text, ha="center", va="center", fontsize=size, color=INK,
                linespacing=1.25,
                bbox=dict(boxstyle="round,pad=0.16", fc="white", ec="none"))


def path(ax, pts, text=None, lx=None, ly=None, size=LBL):
    """Orthogonal polyline through pts, arrow head on the last segment."""
    for a, b in zip(pts, pts[1:-1]):
        ax.plot([a[0], b[0]], [a[1], b[1]], color=LINE, linewidth=1.0)
    arrow(ax, pts[-2], pts[-1])
    if text:
        ax.text(lx, ly, text, ha="center", va="center", fontsize=size, color=INK,
                linespacing=1.25,
                bbox=dict(boxstyle="round,pad=0.16", fc="white", ec="none"))


def canvas(w=8.4, h=3.6, ylim=5):
    fig, ax = plt.subplots(figsize=(w, h))
    ax.set_xlim(0, 10)
    ax.set_ylim(0, ylim)
    ax.axis("off")
    fig.subplots_adjust(left=0, right=1, top=1, bottom=0)
    return fig, ax


def save(fig, name):
    path_ = os.path.join(OUT, name)
    fig.savefig(path_, dpi=300, facecolor="white", bbox_inches="tight", pad_inches=0.08)
    plt.close(fig)
    print("wrote", path_)


# ---------------------------------------------------------------- architecture
fig, ax = canvas(8.2, 4.4)
ax.text(5, 4.75, "Browser", ha="center", va="center", fontsize=9.5, color=INK, fontweight="bold")
ax.add_patch(Rectangle((0.3, 4.25), 9.4, 1.0, fill=False, edgecolor=LINE, linewidth=1.0, linestyle="--"))
box(ax, 1.0, 4.42, 3.4, 0.62, "HTML / CSS / JavaScript\n(embedded in Server.cpp)", 8.5)
box(ax, 5.4, 4.42, 3.4, 0.62, "fetch() client for the\nJSON REST API", 8.5)

arrow(ax, (5.0, 4.22), (5.0, 3.92), "HTTP + JSON on 127.0.0.1:8080")

box(ax, 1.0, 3.25, 8.0, 0.62, "Server.cpp  -  cpp-httplib router (single header, no framework)", 9, fill=ACCENT, weight="bold")

arrow(ax, (5.0, 3.24), (5.0, 3.0))

box(ax, 0.5, 2.3, 2.1, 0.62, "NoteStore\nnotes + search", 8.5)
box(ax, 2.8, 2.3, 2.1, 0.62, "FileIO\nread / write .md", 8.5)
box(ax, 5.1, 2.3, 2.1, 0.62, "PreviewEngine\nMarkdown to HTML", 8.5)
box(ax, 7.4, 2.3, 2.1, 0.62, "PdfExport\nheadless print", 8.5)

arrow(ax, (1.55, 2.29), (1.55, 2.02))
arrow(ax, (3.85, 2.29), (3.85, 2.02))
arrow(ax, (8.45, 2.29), (8.45, 2.02))

box(ax, 0.5, 1.4, 2.1, 0.6, "notes.db\nSQLite + FTS5", 8.5, fill="#f7f7f7", rounded=False)
box(ax, 2.8, 1.4, 2.1, 0.6, "notes/*.md\nplain text", 8.5, fill="#f7f7f7", rounded=False)
box(ax, 7.4, 1.4, 2.1, 0.6, "Edge or Chrome\n--print-to-pdf", 8.5, fill="#f7f7f7", rounded=False)

ax.text(5.0, 0.75, "Data layer", ha="center", va="center", fontsize=9, color=LINE)
ax.text(5.0, 0.35, "The browser talks to one local process; that process owns the data.",
        ha="center", va="center", fontsize=8, color=LINE, style="italic")
save(fig, "fig-architecture.png")

# ------------------------------------------------------------------- use case
fig, ax = canvas(7.6, 4.6)
ax.add_patch(Rectangle((2.4, 0.35), 5.4, 4.35, fill=False, edgecolor=LINE, linewidth=1.2))
ax.text(5.1, 4.5, "Mini-Obsidian", ha="center", fontsize=9.5, color=INK, fontweight="bold")

cases = [
    ("Create a note", 3.9),
    ("Open / edit a note", 3.3),
    ("Rename a note", 2.7),
    ("Delete a note", 2.1),
    ("Search notes", 1.5),
    ("Export note to PDF", 0.9),
]
for label, y in cases:
    ax.add_patch(Ellipse((5.1, y), 3.6, 0.52, facecolor=FILL, edgecolor=LINE, linewidth=1.0))
    ax.text(5.1, y, label, ha="center", va="center", fontsize=8.5, color=INK)

ax.text(1.0, 2.6, "User", ha="center", va="center", fontsize=9.5, color=INK, fontweight="bold")
ax.plot([1.0], [2.25], marker="o", markersize=10, color=LINE)
ax.plot([1.0, 1.0], [2.1, 1.45], color=LINE, linewidth=1.5)
ax.plot([0.7, 1.3], [1.9, 1.9], color=LINE, linewidth=1.5)
ax.plot([1.0, 0.7], [1.45, 1.0], color=LINE, linewidth=1.5)
ax.plot([1.0, 1.3], [1.45, 1.0], color=LINE, linewidth=1.5)

for _, y in cases:
    ax.add_patch(FancyArrowPatch((1.35, 2.0), (3.25, y), arrowstyle="-",
                                 linewidth=0.8, color=LINE))
save(fig, "fig-usecase.png")

# ------------------------------------------------------------ context diagram
fig, ax = canvas(7.6, 3.4, ylim=5)
box(ax, 0.6, 2.05, 2.0, 0.9, "User", 10, weight="bold")
ax.add_patch(Circle((6.4, 2.5), 0.78, facecolor=ACCENT, edgecolor=LINE, linewidth=1.1))
ax.text(6.4, 2.5, "0\nMini-Obsidian", ha="center", va="center", fontsize=8.6,
        color=INK, fontweight="bold", linespacing=1.3)

arrow(ax, (2.65, 2.75), (5.6, 2.9), "create, save, search, export", rad=-0.12, ty=0.28)
arrow(ax, (5.6, 2.1), (2.65, 2.22), "note list, preview, status", rad=-0.1, ty=-0.2)

box(ax, 5.2, 0.35, 2.4, 0.5, "D1  notes.db  +  notes/*.md", 8, fill="#f7f7f7", rounded=False)
arrow(ax, (6.4, 1.72), (6.4, 0.9), None)
ax.text(6.55, 1.3, "save / load", ha="left", va="center", fontsize=LBL, color=INK)

ax.text(5.0, 4.55, "Context level (DFD-0): one external entity, one process, one store.",
        ha="center", va="center", fontsize=8, color=LINE, style="italic")
save(fig, "fig-context.png")

# -------------------------------------------------------------------- DFD-1
fig, ax = canvas(8.6, 4.2, ylim=5.0)

box(ax, 0.25, 2.30, 1.5, 0.85, "User", 9.5, weight="bold")

for cx, cy, label in [(3.55, 4.35, "1.0\nNote manager"), (3.55, 1.15, "2.0\nSearch"),
                      (6.50, 3.35, "3.0\nPreview"), (6.50, 1.15, "4.0\nPDF export")]:
    ax.add_patch(Ellipse((cx, cy), 2.0, 0.90, facecolor=FILL, edgecolor=LINE, linewidth=1.0))
    ax.text(cx, cy, label, ha="center", va="center", fontsize=8.4, color=INK,
            linespacing=1.3)

box(ax, 8.20, 4.09, 1.60, 0.52, "D1  notes.db", 8, fill="#f7f7f7", rounded=False)
box(ax, 8.20, 0.84, 1.60, 0.62, "D2  disk files\nnotes/*.md, *.pdf", 7.6,
    fill="#f7f7f7", rounded=False)

# user <-> note manager
arrow(ax, (1.75, 3.08), (2.55, 4.05), "note, title", ty=-0.22, tx=0.28)
path(ax, [(2.58, 4.58), (0.95, 4.58), (0.95, 3.16)], "notes, status", lx=1.85, ly=4.72)

# user <-> search
arrow(ax, (1.75, 2.40), (2.55, 1.50), "search words", ty=0.20, tx=0.34)
path(ax, [(2.58, 0.95), (0.95, 0.95), (0.95, 2.29)], "matching notes", lx=1.85, ly=0.79)

# note manager -> preview -> pdf
arrow(ax, (4.62, 4.22), (5.45, 3.62), "note text", ty=0.24, tx=0.25)
arrow(ax, (6.50, 2.88), (6.50, 1.62), "HTML", tx=0.30)

# note manager -> store
arrow(ax, (4.58, 4.35), (8.18, 4.35), "save / load notes", ty=0.16)

# preview -> .md file (lane under the preview row)
path(ax, [(3.55, 3.90), (3.55, 2.55), (8.90, 2.55), (8.90, 1.48)],
     "write .md file", lx=5.10, ly=2.70)

# pdf export writes the file
arrow(ax, (7.52, 1.15), (8.18, 1.15), "PDF file", ty=0.15)
save(fig, "fig-dfd.png")

# ----------------------------------------------------------------- flowchart
fig, ax = canvas(5.6, 6.6, ylim=8.9)
steps = [
    (7.9, "Start: run.bat or mini_obsidian.exe"),
    (6.9, "Open notes.db, create tables if missing"),
    (5.9, "Import notes/*.md that the database\n does not know about"),
    (4.9, "Start HTTP server on 127.0.0.1:8080"),
    (3.9, "Browser loads the page and notes list"),
    (2.9, "User action: create, save, search,\n export or delete"),
    (1.9, "Server updates database, search index\nand the .md file"),
    (0.9, "Send JSON or HTML back to the page"),
]
for y, text in steps:
    box(ax, 1.0, y, 4.6, 0.72, text, 8.3)

for i in range(len(steps) - 1):
    arrow(ax, (3.3, steps[i][0]), (3.3, steps[i + 1][0] + 0.72))

# loop: the page waits for the next action
ax.plot([1.0, 0.55], [1.26, 1.26], color=LINE, linewidth=1.0)
ax.plot([0.55, 0.55], [1.26, 3.26], color=LINE, linewidth=1.0)
arrow(ax, (0.55, 3.26), (0.98, 3.26))
ax.text(0.32, 2.3, "next request", fontsize=LBL, color=INK, rotation=90,
        ha="center", va="center")
save(fig, "fig-flowchart.png")

print("all figures done")
