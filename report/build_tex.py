# -*- coding: utf-8 -*-
"""Builds the LaTeX (Overleaf) version of the report from content.py."""
import os

import content as C

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
OUTDIR = os.path.join(HERE, "latex")
OUT = os.path.join(OUTDIR, "main.tex")

SPECIAL = {
    "\\": r"\textbackslash{}",
    "&": r"\&",
    "%": r"\%",
    "$": r"\$",
    "#": r"\#",
    "_": r"\_",
    "{": r"\{",
    "}": r"\}",
    "~": r"\textasciitilde{}",
    "^": r"\textasciicircum{}",
    "<": r"\textless{}",
    ">": r"\textgreater{}",
}


def tex(text):
    out = []
    for ch in text:
        out.append(SPECIAL.get(ch, ch))
    return "".join(out).replace("--", "-{}-")


def table(caption, header, rows):
    cols = len(header)
    width = 15.0 / cols
    spec = "|" + "|".join([f"p{{{width:.2f}cm}}"] * cols) + "|"
    lines = [
        r"\begin{table}[H]",
        r"\centering",
        rf"\caption{{{tex(caption.split(': ', 1)[1])}}}",
        rf"\label{{tab:{tex(caption.split(':')[0].replace(' ', '-').lower())}}}",
        rf"\begin{{tabular}}{{{spec}}}",
        r"\hline",
        " & ".join(rf"\textbf{{{tex(h)}}}" for h in header) + r" \\ \hline",
    ]
    for row in rows:
        lines.append(" & ".join(tex(cell) for cell in row) + r" \\ \hline")
    lines += [r"\end{tabular}", r"\end{table}", ""]
    return "\n".join(lines)


def figure(name, caption, width_in):
    label = caption.split(":")[0].replace(" ", "-").lower()
    return "\n".join([
        r"\begin{figure}[H]",
        r"\centering",
        rf"\includegraphics[width={min(width_in, 6.0):.2f}in]{{{name}}}",
        rf"\caption{{{tex(caption.split(': ', 1)[1])}}}",
        rf"\label{{fig:{tex(label)}}}",
        r"\end{figure}",
        "",
    ])


def code(path, size=r"\scriptsize"):
    with open(path, encoding="utf-8", errors="replace") as fh:
        body = fh.read().rstrip("\n")
    return "\n".join([
        r"\begin{lstlisting}[language=C++,basicstyle=" + size + r"\ttfamily,",
        r"breaklines=true,frame=single,numbers=left,numberstyle=\tiny,",
        r"columns=fullflexible,keepspaces=true,showstringspaces=false]",
        body,
        r"\end{lstlisting}",
        "",
    ])


HEADER = r"""\documentclass[12pt,a4paper]{report}
\usepackage[T1]{fontenc}
\usepackage[a4paper,top=2.4cm,bottom=2.4cm,left=3.0cm,right=2.5cm]{geometry}
\usepackage{graphicx}
\usepackage{float}
\usepackage{setspace}
\usepackage{listings}
\usepackage{xcolor}
\usepackage[hidelinks]{hyperref}
\graphicspath{{../assets/}}
\onehalfspacing
\setlength{\parindent}{0pt}
\setlength{\parskip}{6pt}
\renewcommand{\baselinestretch}{1.15}
"""


def cover():
    rows = " \\\\\n".join(f"{tex(n)} & {tex(i)} & {tex(k)}" for n, i, k in C.STUDENTS)
    return rf"""
\begin{{titlepage}}
\setlength{{\parindent}}{{0pt}}
\vspace*{{0.5cm}}
\begin{{center}}
A project\\[0.3cm]
{{\large\bfseries {tex(C.TITLE)}}}\\[0.6cm]
{tex(C.COURSE)}\\[1.0cm]
{{\bfseries SUBMITTED BY}}\\[0.2cm]
\begin{{tabular}}{{l l l}}
\textbf{{Name}} & \textbf{{ID}} & \textbf{{Intake}} \\ \hline
{rows} \\ \hline
\end{{tabular}}\\[1.0cm]
{{\bfseries SUPERVISED BY:}}\\[0.2cm]
{tex(C.SUPERVISOR)}\\
Assistant Professor,\\
Department of CSE
\end{{center}}
\end{{titlepage}}
"""

def front():
    return rf"""
\thispagestyle{{empty}}
\begin{{center}}
{{\bfseries {tex(C.DEPT)}}}\\[0.2cm]
{{\bfseries {tex(C.UNIVERSITY)}}}\\[0.2cm]
{tex(C.DATE)}
\end{{center}}

\vspace{{0.4cm}}
\begin{{center}}{{\bfseries ABSTRACT}}\end{{center}}

{tex(C.ABSTRACT)}

\newpage
\thispagestyle{{empty}}
\vspace*{{0.4cm}}
\begin{{center}}{{\bfseries\large ACKNOWLEDGEMENT}}\end{{center}}
\vspace{{0.4cm}}

{chr(10).join(tex(p) + chr(10) for p in C.ACKNOWLEDGEMENT.split(chr(10) + chr(10)))}
\newpage
\tableofcontents
\newpage
\listoffigures
\newpage
\listoftables
\newpage
"""


def body():
    out = []
    for block in C.BLOCKS:
        kind = block[0]
        if kind == "chapter":
            out.append(rf"\chapter{{{tex(block[1])}}}")
        elif kind == "h2":
            out.append(rf"\section{{{tex(block[1].split(' ', 1)[1])}}}")
        elif kind == "h3":
            out.append(rf"\subsection{{{tex(block[1].split(' ', 1)[1])}}}")
        elif kind == "p":
            out.append(tex(block[1]))
        elif kind == "bullets":
            out.append(r"\begin{itemize}\setlength\itemsep{2pt}")
            for item in block[1]:
                out.append(rf"  \item {tex(item)}")
            out.append(r"\end{itemize}")
        elif kind == "numbers":
            out.append(r"\begin{enumerate}\setlength\itemsep{2pt}")
            for item in block[1]:
                out.append(rf"  \item {tex(item)}")
            out.append(r"\end{enumerate}")
        elif kind == "table":
            out.append(table(block[1], block[2], block[3]))
        elif kind == "figure":
            out.append(figure(block[1], block[2], block[3]))
        elif kind == "refs_title":
            out.append(rf"\chapter*{{{tex(block[1])}}}")
            out.append(r"\addcontentsline{toc}{chapter}{" + tex(block[1]) + "}")
            out.append(r"\begingroup\raggedright")
        elif kind == "ref":
            out.append(tex(block[1]) + r"\\[4pt]")
    out.append(r"\endgroup")
    return "\n\n".join(out)


def appendices():
    a = [rf"\chapter{{{tex(C.APPENDIX_A[0] + ': ' + C.APPENDIX_A[1])}}}"]
    a.append(tex("This appendix prints the files a reader needs in order to follow the design: "
                 "the entry point, the four work modules, the request router with the embedded "
                 "front end, the automated tests and the build recipe."))
    for rel in C.APPENDIX_A_FILES:
        a.append(rf"\section{{{tex(rel)}}}")
        a.append(code(os.path.join(ROOT, rel)))
    a.append(rf"\section{{Implementation Summary}}")
    a.append(tex(C.APPENDIX_A_SUMMARY))

    return "\n\n".join(a)


def main():
    os.makedirs(OUTDIR, exist_ok=True)
    parts = [HEADER, r"\begin{document}", cover(), front(), body(), appendices(), r"\end{document}", ""]
    with open(OUT, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(parts))
    print("wrote", OUT)


if __name__ == "__main__":
    main()
