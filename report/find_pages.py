# -*- coding: utf-8 -*-
"""Reads the exported PDF and records the page of every figure and table caption."""
import json
import os
import sys

import pymupdf

import content as C

HERE = os.path.dirname(os.path.abspath(__file__))
pdf = sys.argv[1]
SKIP = 6  # cover, abstract and the two content lists

captions = [b[2] for b in C.BLOCKS if b[0] == "figure"] + [b[1] for b in C.BLOCKS if b[0] == "table"]

doc = pymupdf.open(pdf)
pages = {}
for caption in captions:
    needle = caption.split(":")[0] + ":"  # e.g. "Figure 3.1:"
    for i in range(SKIP, doc.page_count):
        text = doc[i].get_text()
        if needle in text and caption[:40] in " ".join(text.split()):
            pages[caption] = i + 1
            break

out = os.path.join(HERE, "page_numbers.json")
with open(out, "w", encoding="utf-8") as fh:
    json.dump(pages, fh, indent=2, ensure_ascii=False)

missing = [c for c in captions if c not in pages]
print(f"found {len(pages)}/{len(captions)} captions")
for c in missing:
    print("MISSING:", c)
