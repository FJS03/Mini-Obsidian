# -*- coding: utf-8 -*-
"""Builds the Word version of the report from content.py."""
import json
import os
import docx
from docx import Document
from docx.enum.section import WD_SECTION
from docx.enum.table import WD_TABLE_ALIGNMENT
from docx.enum.text import WD_ALIGN_PARAGRAPH, WD_BREAK, WD_TAB_ALIGNMENT, WD_TAB_LEADER
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Cm, Pt, Inches, RGBColor

import content as C

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
ASSETS = os.path.join(HERE, "assets")
OUT = os.path.join(HERE, "Mini-Obsidian-Project-Report.docx")

BODY = "Times New Roman"
MONO = "Consolas"


def setup(doc):
    st = doc.styles["Normal"]
    st.font.name = BODY
    st.font.size = Pt(12)
    st.element.rPr.rFonts.set(qn("w:eastAsia"), BODY)
    pf = st.paragraph_format
    pf.line_spacing = 1.5
    pf.space_after = Pt(6)

    for name, size in (("Heading 1", 16), ("Heading 2", 13), ("Heading 3", 12)):
        s = doc.styles[name]
        s.font.name = BODY
        s.font.size = Pt(size)
        s.font.bold = True
        s.font.color.rgb = RGBColor(0, 0, 0)
        s.paragraph_format.space_before = Pt(12)
        s.paragraph_format.space_after = Pt(8)
        s.paragraph_format.keep_with_next = True

    for s in doc.sections:
        s.page_width, s.page_height = Cm(21), Cm(29.7)
        s.top_margin = s.bottom_margin = Cm(2.4)
        s.left_margin = Cm(3.0)
        s.right_margin = Cm(2.5)


def page_number(section):
    p = section.footer.paragraphs[0]
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run = p.add_run()
    for tag, attr in (("w:fldChar", "begin"), ("w:instrText", "PAGE"), ("w:fldChar", "end")):
        el = OxmlElement(tag)
        if tag == "w:fldChar":
            el.set(qn("w:fldCharType"), attr)
        else:
            el.set(qn("xml:space"), "preserve")
            el.text = " PAGE "
        run._r.append(el)
    run.font.size = Pt(10)


def field(paragraph, instr, placeholder):
    r = paragraph.add_run()
    begin = OxmlElement("w:fldChar")
    begin.set(qn("w:fldCharType"), "begin")
    text = OxmlElement("w:instrText")
    text.set(qn("xml:space"), "preserve")
    text.text = f" {instr} "
    sep = OxmlElement("w:fldChar")
    sep.set(qn("w:fldCharType"), "separate")
    shown = OxmlElement("w:t")
    shown.text = placeholder
    end = OxmlElement("w:fldChar")
    end.set(qn("w:fldCharType"), "end")
    for el in (begin, text, sep, shown, end):
        r._r.append(el)


def update_fields(doc):
    settings = doc.settings.element
    el = OxmlElement("w:updateFields")
    el.set(qn("w:val"), "true")
    settings.append(el)


def para(doc, text="", size=12, bold=False, italic=False, align=None,
         space_after=6, font=BODY, spacing=1.5, indent=None, hanging=None):
    p = doc.add_paragraph()
    run = p.add_run(text)
    run.font.name = font
    run.font.size = Pt(size)
    run.bold = bold
    run.italic = italic
    p.paragraph_format.space_after = Pt(space_after)
    p.paragraph_format.line_spacing = spacing
    if align is not None:
        p.alignment = align
    if indent is not None:
        p.paragraph_format.left_indent = Cm(indent)
    if hanging is not None:
        p.paragraph_format.first_line_indent = Cm(-hanging)
    return p


def shade(cell, hex_fill):
    tcPr = cell._tc.get_or_add_tcPr()
    el = OxmlElement("w:shd")
    el.set(qn("w:val"), "clear")
    el.set(qn("w:fill"), hex_fill)
    tcPr.append(el)


def table(doc, caption, header, rows):
    para(doc, caption, size=10, italic=True, align=WD_ALIGN_PARAGRAPH.CENTER,
         space_after=4, spacing=1.0)

    t = doc.add_table(rows=1, cols=len(header))
    t.style = "Table Grid"
    t.alignment = WD_TABLE_ALIGNMENT.CENTER
    t.autofit = True

    for cell, text in zip(t.rows[0].cells, header):
        cell.text = ""
        p = cell.paragraphs[0]
        run = p.add_run(text)
        run.bold = True
        run.font.size = Pt(10)
        run.font.name = BODY
        p.paragraph_format.space_after = Pt(2)
        p.paragraph_format.line_spacing = 1.0
        shade(cell, "EDF0F4")

    for row in rows:
        cells = t.add_row().cells
        for cell, text in zip(cells, row):
            cell.text = ""
            p = cell.paragraphs[0]
            run = p.add_run(text)
            run.font.size = Pt(10)
            run.font.name = BODY
            p.paragraph_format.space_after = Pt(2)
            p.paragraph_format.line_spacing = 1.0

    doc.add_paragraph().paragraph_format.space_after = Pt(2)


def figure(doc, name, caption, width_in):
    path = os.path.join(ASSETS, name)
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.space_before = Pt(6)
    p.paragraph_format.space_after = Pt(4)
    p.add_run().add_picture(path, width=Inches(min(width_in, 6.0)))
    para(doc, caption, size=10, italic=True, align=WD_ALIGN_PARAGRAPH.CENTER,
         space_after=10, spacing=1.0)


def code_block(doc, text, size=8):
    p = doc.add_paragraph()
    p.paragraph_format.space_after = Pt(8)
    p.paragraph_format.line_spacing = 1.0
    p.paragraph_format.left_indent = Cm(0.2)
    lines = text.replace("\t", "    ").split("\n")
    run = p.add_run()
    run.font.name = MONO
    run.font.size = Pt(size)
    for i, line in enumerate(lines):
        if i:
            run.add_break(WD_BREAK.LINE)
        run.add_text(line)


def cover(doc):
    para(doc, "A project", size=12, align=WD_ALIGN_PARAGRAPH.CENTER, spacing=1.0, space_after=16)
    para(doc, C.TITLE, size=17, bold=True, align=WD_ALIGN_PARAGRAPH.CENTER, spacing=1.0, space_after=16)
    logo_path = os.path.join(ASSETS, "bubt-logo.png")
    if os.path.exists(logo_path):
        p = doc.add_paragraph()
        p.alignment = WD_ALIGN_PARAGRAPH.CENTER
        p.paragraph_format.space_after = Pt(16)
        p.add_run().add_picture(logo_path, width=Inches(1.5))
    para(doc, C.COURSE, size=12, align=WD_ALIGN_PARAGRAPH.CENTER, spacing=1.0, space_after=32)
    para(doc, "SUBMITTED BY", size=11, bold=True, align=WD_ALIGN_PARAGRAPH.LEFT, spacing=1.0, space_after=2)

    t = doc.add_table(rows=1, cols=3)
    for cell, text in zip(t.rows[0].cells, ("Name", "ID", "Intake")):
        cell.text = ""
        run = cell.paragraphs[0].add_run(text)
        run.bold = True
        run.font.size = Pt(12)
        run.font.name = BODY
        cell.paragraphs[0].alignment = WD_ALIGN_PARAGRAPH.LEFT
    for name, sid, intake in C.STUDENTS:
        cells = t.add_row().cells
        for cell, text in zip(cells, (name, sid, intake)):
            cell.text = ""
            p = cell.paragraphs[0]
            p.alignment = WD_ALIGN_PARAGRAPH.LEFT
            run = p.add_run(text)
            run.font.size = Pt(12)
            run.font.name = BODY

    doc.add_paragraph()
    doc.add_paragraph()
    doc.add_paragraph()
    doc.add_paragraph()
    doc.add_paragraph()
    para(doc, "SUPERVISED BY:", size=11, bold=True, align=WD_ALIGN_PARAGRAPH.LEFT, spacing=1.0, space_after=2)
    para(doc, C.SUPERVISOR, size=12, align=WD_ALIGN_PARAGRAPH.LEFT, spacing=1.0, space_after=0)
    para(doc, "Assistant Professor,", size=11, italic=True, align=WD_ALIGN_PARAGRAPH.LEFT, spacing=1.0, space_after=0)
    para(doc, "Department of CSE", size=11, italic=True, align=WD_ALIGN_PARAGRAPH.LEFT, spacing=1.0, space_after=0)

def front_matter(doc):
    doc.add_page_break()
    for text, size, bold in ((C.DEPT, 13, True), (C.UNIVERSITY, 13, True),
                             (C.DATE, 12, False)):
        para(doc, text, size=size, bold=bold, align=WD_ALIGN_PARAGRAPH.CENTER, spacing=1.0)

    doc.add_paragraph()
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run = p.add_run("ABSTRACT")
    run.bold = True
    run.font.size = Pt(14)
    run.font.name = BODY

    para(doc, C.ABSTRACT, align=WD_ALIGN_PARAGRAPH.JUSTIFY)

    doc.add_page_break()
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run = p.add_run("ACKNOWLEDGEMENT")
    run.bold = True
    run.font.size = Pt(14)
    run.font.name = BODY
    doc.add_paragraph()
    for ack_para in C.ACKNOWLEDGEMENT.split("\n\n"):
        para(doc, ack_para, align=WD_ALIGN_PARAGRAPH.JUSTIFY)

    doc.add_page_break()
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run = p.add_run("TABLE OF CONTENTS")
    run.bold = True
    run.font.size = Pt(14)
    run.font.name = BODY
    p.paragraph_format.space_after = Pt(12)

    hint = doc.add_paragraph()
    field(hint, 'TOC \\o "1-3" \\h \\z \\u',
          "Right-click here and choose Update Field to build the contents list.")
    hint.paragraph_format.space_after = Pt(6)

    doc.add_page_break()
    pages = {}
    map_path = os.path.join(HERE, "page_numbers.json")
    if os.path.exists(map_path):
        with open(map_path, encoding="utf-8") as fh:
            pages = json.load(fh)

    for title, items in (("LIST OF FIGURES", figures()), ("LIST OF TABLES", tables())):
        p = doc.add_paragraph()
        p.alignment = WD_ALIGN_PARAGRAPH.CENTER
        run = p.add_run(title)
        run.bold = True
        run.font.size = Pt(14)
        run.font.name = BODY
        p.paragraph_format.space_after = Pt(10)
        for caption in items:
            entry = doc.add_paragraph()
            entry.paragraph_format.left_indent = Cm(0.6)
            entry.paragraph_format.space_after = Pt(4)
            entry.paragraph_format.line_spacing = 1.15
            entry.paragraph_format.tab_stops.add_tab_stop(
                Cm(15.3), WD_TAB_ALIGNMENT.RIGHT, WD_TAB_LEADER.DOTS)
            run = entry.add_run(caption + "\t" + str(pages.get(caption, "")))
            run.font.size = Pt(11)
            run.font.name = BODY
        doc.add_paragraph()


def figures():
    return [b[2] for b in C.BLOCKS if b[0] == "figure"]


def tables():
    return [b[1] for b in C.BLOCKS if b[0] == "table"]


def chapter_heading(doc, number, title):
    doc.add_page_break()
    para(doc, f"CHAPTER {number:02d}", size=12, bold=True,
         align=WD_ALIGN_PARAGRAPH.CENTER, spacing=1.0, space_after=2)
    h = doc.add_heading(title, level=1)
    h.alignment = WD_ALIGN_PARAGRAPH.CENTER


def body(doc):
    chapter = 0
    for block in C.BLOCKS:
        kind = block[0]

        if kind == "chapter":
            chapter += 1
            chapter_heading(doc, chapter, block[1])
        elif kind == "h2":
            doc.add_heading(block[1], level=2)
        elif kind == "h3":
            doc.add_heading(block[1], level=3)
        elif kind == "p":
            para(doc, block[1], align=WD_ALIGN_PARAGRAPH.JUSTIFY)
        elif kind == "bullets":
            for item in block[1]:
                para(doc, "\u2022  " + item, align=WD_ALIGN_PARAGRAPH.JUSTIFY,
                     indent=1.0, hanging=0.5, space_after=2, spacing=1.3)
            doc.add_paragraph().paragraph_format.space_after = Pt(2)
        elif kind == "numbers":
            for i, item in enumerate(block[1], start=1):
                para(doc, f"{i}.  " + item, align=WD_ALIGN_PARAGRAPH.JUSTIFY,
                     indent=1.0, hanging=0.5, space_after=2, spacing=1.3)
            doc.add_paragraph().paragraph_format.space_after = Pt(2)
        elif kind == "table":
            table(doc, block[1], block[2], block[3])
        elif kind == "figure":
            figure(doc, block[1], block[2], block[3])
        elif kind == "refs_title":
            doc.add_page_break()
            h = doc.add_heading(block[1], level=1)
            h.alignment = WD_ALIGN_PARAGRAPH.LEFT
        elif kind == "ref":
            para(doc, block[1], size=11, spacing=1.15, indent=1.2, hanging=1.2,
                 align=WD_ALIGN_PARAGRAPH.LEFT, space_after=6)


def appendix(doc, letter, title, files, summary=None, intro=None):
    doc.add_page_break()
    h = doc.add_heading(f"Appendix {letter}: {title}", level=1)
    h.alignment = WD_ALIGN_PARAGRAPH.CENTER

    if intro:
        para(doc, intro, align=WD_ALIGN_PARAGRAPH.JUSTIFY)

    for i, rel in enumerate(files, start=1):
        path = os.path.join(ROOT, rel)
        with open(path, encoding="utf-8", errors="replace") as fh:
            text = fh.read().rstrip("\n")
        doc.add_heading(f"{letter.upper()}.{i} {rel}", level=2)
        code_block(doc, text)

    if summary:
        doc.add_heading(f"{letter.upper()}.{len(files) + 1} Implementation Summary", level=2)
        para(doc, summary, align=WD_ALIGN_PARAGRAPH.JUSTIFY)


def main():
    doc = Document()
    setup(doc)
    page_number(doc.sections[0])

    cover(doc)
    front_matter(doc)
    body(doc)

    appendix(doc, "A", C.APPENDIX_A[1], C.APPENDIX_A_FILES, summary=C.APPENDIX_A_SUMMARY,
             intro="This appendix prints the files a reader needs in order to follow the design: "
                   "the entry point, the four work modules, the request router with the embedded "
                   "front end, the automated tests and the build recipe.")

    update_fields(doc)
    doc.save(OUT)

    total = 0
    for rel in C.APPENDIX_A_FILES:
        with open(os.path.join(ROOT, rel), encoding="utf-8", errors="replace") as fh:
            total += len(fh.read().splitlines())
    print("wrote", OUT)
    print("appendix lines:", total)


if __name__ == "__main__":
    main()
