#!/usr/bin/env python3
"""Build and serve the X book as static HTML.

No third-party dependencies: a small Markdown renderer covers the constructs
used by book/*.md (headings, paragraphs, fences, lists, blockquotes, tables,
inline code, links and emphasis).

Usage:
    python3 scripts/book.py build
    python3 scripts/book.py serve [--port 9797]
"""

import argparse
import html
import http.server
import os
import re
import socketserver
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BOOK = ROOT / "book"
OUT = ROOT / "build" / "book"

CSS = """
:root {
  --bg: #f7f4ee;
  --panel: #efe9dd;
  --ink: #22201c;
  --muted: #6f685d;
  --line: #d9d1c2;
  --accent: #8a3ffc;
  --code-bg: #221f1a;
  --code-ink: #f6f1e7;
}
* { box-sizing: border-box; }
html { scroll-behavior: smooth; }
body {
  margin: 0;
  background: var(--bg);
  color: var(--ink);
  font: 17px/1.7 ui-serif, Georgia, Cambria, "Times New Roman", serif;
}
a { color: var(--accent); text-decoration: none; }
a:hover { text-decoration: underline; }
.layout { display: grid; grid-template-columns: 300px minmax(0, 1fr); min-height: 100vh; }
aside {
  border-right: 1px solid var(--line);
  background: var(--panel);
  padding: 28px 22px;
  position: sticky;
  top: 0;
  height: 100vh;
  overflow-y: auto;
}
aside .brand { font: 700 22px/1.2 ui-sans-serif, system-ui, sans-serif; letter-spacing: -.02em; }
aside .sub { color: var(--muted); font-size: 13px; margin: 6px 0 22px; }
nav { margin-top: 8px; }
nav ol { list-style: none; margin: 0 0 18px; padding: 0; }
nav li { margin: 2px 0; }
nav a { display: block; padding: 5px 8px; border-radius: 6px; color: var(--ink); font: 13px/1.35 ui-sans-serif, system-ui, sans-serif; }
nav a:hover { background: rgba(0,0,0,.05); text-decoration: none; }
nav a.active { background: var(--ink); color: var(--bg); }
nav .part {
  margin: 20px 0 6px;
  color: var(--muted);
  font: 700 10px/1.3 ui-sans-serif, system-ui, sans-serif;
  letter-spacing: .11em;
  text-transform: uppercase;
}
main { max-width: 860px; padding: 56px 48px 96px; }
.page-meta { color: var(--muted); font: 12px/1.4 ui-sans-serif, system-ui, sans-serif; letter-spacing: .08em; text-transform: uppercase; }
h1, h2, h3, h4 { font-family: ui-sans-serif, system-ui, sans-serif; line-height: 1.2; letter-spacing: -.02em; }
h1 { font-size: 44px; margin: 10px 0 22px; }
h2 { font-size: 28px; margin: 46px 0 14px; padding-top: 10px; border-top: 1px solid var(--line); }
h3 { font-size: 21px; margin: 32px 0 10px; }
h4 { font-size: 17px; margin: 24px 0 8px; }
p { margin: 0 0 16px; }
ul, ol { margin: 0 0 18px; padding-left: 26px; }
li { margin: 5px 0; }
code {
  font: 0.9em/1.5 ui-monospace, SFMono-Regular, Menlo, Consolas, monospace;
  background: rgba(0,0,0,.06);
  padding: 1px 5px;
  border-radius: 4px;
}
pre {
  background: var(--code-bg);
  color: var(--code-ink);
  padding: 18px 20px;
  border-radius: 10px;
  overflow-x: auto;
  margin: 18px 0 22px;
  font: 13.5px/1.6 ui-monospace, SFMono-Regular, Menlo, Consolas, monospace;
}
pre code { background: none; padding: 0; color: inherit; font-size: inherit; }
blockquote {
  margin: 18px 0;
  padding: 14px 18px;
  border-left: 4px solid var(--accent);
  background: rgba(138,63,252,.06);
  border-radius: 0 8px 8px 0;
  color: #3a342d;
}
blockquote p:last-child { margin-bottom: 0; }
table { width: 100%; border-collapse: collapse; margin: 18px 0 24px; font-size: 15px; }
th, td { text-align: left; padding: 8px 10px; border-bottom: 1px solid var(--line); vertical-align: top; }
th { font-family: ui-sans-serif, system-ui, sans-serif; font-size: 13px; text-transform: uppercase; letter-spacing: .05em; color: var(--muted); }
hr { border: 0; border-top: 1px solid var(--line); margin: 34px 0; }
.pager { display: flex; justify-content: space-between; gap: 16px; margin-top: 56px; padding-top: 22px; border-top: 1px solid var(--line); font-family: ui-sans-serif, system-ui, sans-serif; font-size: 14px; }
.pager a { max-width: 45%; }
.pager .next { text-align: right; margin-left: auto; }
.hint { color: var(--muted); font-size: 12px; margin-top: 22px; font-family: ui-sans-serif, system-ui, sans-serif; }
@media (max-width: 840px) {
  .layout { grid-template-columns: 1fr; }
  aside { position: static; height: auto; border-right: 0; border-bottom: 1px solid var(--line); }
  main { padding: 32px 20px 72px; }
  h1 { font-size: 34px; }
}
"""


def esc(s):
    return html.escape(s, quote=False)


def inline(text):
    """Inline Markdown with code spans protected from emphasis/link parsing."""
    text = esc(text)
    codes = []

    def stash(m):
        codes.append(m.group(1))
        return "\x00%d\x00" % (len(codes) - 1)

    text = re.sub(r"`([^`]+)`", stash, text)

    def link(m):
        label, href = m.group(1), m.group(2)
        href = href.strip()
        if href.endswith(".md"):
            href = href[:-3] + ".html"
        return '<a href="%s">%s</a>' % (href, label)

    text = re.sub(r"\[([^\]]+)\]\(([^)]+)\)", link, text)
    text = re.sub(r"\*\*([^*]+)\*\*", r"<strong>\1</strong>", text)
    text = re.sub(r"(?<!\*)\*([^*]+)\*(?!\*)", r"<em>\1</em>", text)
    text = text.replace("  \n", "<br>\n")

    def unstash(m):
        i = int(m.group(1))
        return "<code>%s</code>" % codes[i]

    return re.sub(r"\x00(\d+)\x00", unstash, text)


def split_row(line):
    """Split a Markdown table row, honouring backslash-escaped pipes."""
    line = line.strip()
    if line.startswith("|"):
        line = line[1:]
    if line.endswith("|") and not line.endswith("\\|"):
        line = line[:-1]
    cells = []
    cur = []
    i = 0
    while i < len(line):
        ch = line[i]
        if ch == "\\" and i + 1 < len(line) and line[i + 1] == "|":
            cur.append("|")
            i += 2
            continue
        if ch == "|":
            cells.append("".join(cur).strip())
            cur = []
            i += 1
            continue
        cur.append(ch)
        i += 1
    cells.append("".join(cur).strip())
    return cells


def render(md):
    lines = md.splitlines()
    out = []
    i = 0
    n = len(lines)
    while i < n:
        line = lines[i]
        if not line.strip():
            i += 1
            continue
        # fenced code
        m = re.match(r"^```(.*)$", line)
        if m:
            lang = m.group(1).strip()
            i += 1
            buf = []
            while i < n and not lines[i].startswith("```"):
                buf.append(lines[i])
                i += 1
            if i < n:
                i += 1
            cls = ' class="language-%s"' % esc(lang) if lang else ""
            out.append("<pre><code%s>%s</code></pre>" % (cls, esc("\n".join(buf))))
            continue
        # heading
        m = re.match(r"^(#{1,6})\s+(.*)$", line)
        if m:
            level = len(m.group(1))
            out.append("<h%d>%s</h%d>" % (level, inline(m.group(2)), level))
            i += 1
            continue
        # horizontal rule
        if re.match(r"^---+\s*$", line):
            out.append("<hr>")
            i += 1
            continue
        # blockquote
        if line.startswith(">"):
            buf = []
            while i < n and lines[i].startswith(">"):
                buf.append(re.sub(r"^>\s?", "", lines[i]))
                i += 1
            paras = "\n".join(buf).split("\n\n")
            inner = "".join("<p>%s</p>" % inline(p.replace("\n", " "))
                            for p in paras if p.strip())
            out.append("<blockquote>%s</blockquote>" % inner)
            continue
        # table
        if "|" in line and i + 1 < n and re.match(r"^\s*\|?[\s:|-]+\|?\s*$", lines[i + 1]):
            header = split_row(line)
            i += 2
            rows = []
            while i < n and "|" in lines[i] and lines[i].strip():
                rows.append(split_row(lines[i]))
                i += 1
            out.append("<table><thead><tr>%s</tr></thead><tbody>" % "".join(
                "<th>%s</th>" % inline(c) for c in header))
            for row in rows:
                out.append("<tr>%s</tr>" % "".join(
                    "<td>%s</td>" % inline(c) for c in row))
            out.append("</tbody></table>")
            continue
        # lists
        m = re.match(r"^(\s*)([-*]|\d+\.)\s+(.*)$", line)
        if m:
            ordered = bool(re.match(r"\d+\.", m.group(2)))
            tag = "ol" if ordered else "ul"
            items = []
            while i < n:
                mm = re.match(r"^(\s*)([-*]|\d+\.)\s+(.*)$", lines[i])
                if not mm:
                    break
                items.append(inline(mm.group(3)))
                i += 1
            out.append("<%s>%s</%s>" % (tag, "".join("<li>%s</li>" % x for x in items), tag))
            continue
        # paragraph
        buf = []
        while i < n and lines[i].strip():
            nxt = lines[i]
            if re.match(r"^(#{1,6})\s+", nxt) or nxt.startswith("```") or nxt.startswith(">"):
                break
            if re.match(r"^(\s*)([-*]|\d+\.)\s+", nxt) or re.match(r"^---+\s*$", nxt):
                break
            if "|" in nxt and i + 1 < n and re.match(r"^\s*\|?[\s:|-]+\|?\s*$", lines[i + 1]):
                break
            buf.append(nxt.strip())
            i += 1
        if buf:
            out.append("<p>%s</p>" % inline(" ".join(buf)))
        else:
            i += 1
    return "\n".join(out)


def title_of(path):
    for line in path.read_text(encoding="utf-8").splitlines():
        if line.startswith("# "):
            return line[2:].strip()
    return path.stem


def structure():
    """Return [(part_title, [paths])] from book/order.txt.

    Unlisted Markdown files are appended under "More" so adding a file never
    makes it silently disappear from the build.
    """
    listed = []
    parts = []
    current = "Contents"
    manifest = BOOK / "order.txt"
    if manifest.exists():
        for raw in manifest.read_text(encoding="utf-8").splitlines():
            line = raw.strip()
            if not line:
                continue
            if line.startswith("#"):
                current = line.lstrip("#").strip()
                continue
            path = BOOK / line
            if path.exists():
                if not parts or parts[-1][0] != current:
                    parts.append((current, []))
                parts[-1][1].append(path)
                listed.append(path.name)
    files = sorted([p for p in BOOK.glob("*.md") if p.name != "README.md"],
                   key=lambda p: p.name)
    extra = [p for p in files if p.name not in listed]
    if extra:
        parts.append(("More", extra))
    return parts


def pages():
    cover = BOOK / "README.md"
    flat = [p for _, group in structure() for p in group]
    return ([cover] if cover.exists() else []) + flat


def build():
    OUT.mkdir(parents=True, exist_ok=True)
    items = pages()
    parts = structure()
    titles = {p.name: ("Cover" if p.name == "README.md" else title_of(p)) for p in items}
    for idx, src in enumerate(items):
        nav = '<ol><li><a href="/index.html"%s>Cover</a></li></ol>' % (
            ' class="active"' if src.name == "README.md" else "")
        for part, group in parts:
            nav += '<div class="part">%s</div><ol>' % esc(part)
            for p in group:
                nav += '<li><a href="/%s"%s>%s</a></li>' % (
                    p.stem + ".html",
                    ' class="active"' if p == src else "",
                    esc(titles[p.name]))
            nav += "</ol>"
        md = src.read_text(encoding="utf-8")
        body = render(md)
        name = "index.html" if src.name == "README.md" else src.stem + ".html"
        prev = items[idx - 1] if idx > 0 else None
        nxt = items[idx + 1] if idx + 1 < len(items) else None
        pager = ['<div class="pager">']
        if prev:
            pager.append('<a href="/%s">&larr; %s</a>' % (
                "index.html" if prev.name == "README.md" else prev.stem + ".html",
                esc(titles[prev.name])))
        if nxt:
            pager.append('<a class="next" href="/%s">%s &rarr;</a>' % (
                nxt.stem + ".html", esc(titles[nxt.name])))
        pager.append("</div>")
        page = """<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>{title} — The X book</title>
<style>{css}</style></head>
<body><div class="layout">
<aside><div class="brand">X</div><div class="sub">the book · {count} pages</div>
<nav>{nav}</nav><div class="hint">j / k to turn pages</div></aside>
<main><div class="page-meta">The X book</div>
{body}
{pager}
</main></div>
<script>
const prev = document.querySelector('.pager a:not(.next)');
const next = document.querySelector('.pager a.next');
addEventListener('keydown', e => {{
  if (e.target.tagName === 'INPUT' || e.target.tagName === 'TEXTAREA') return;
  if (e.key === 'j' && next) location.href = next.href;
  if (e.key === 'k' && prev) location.href = prev.href;
}});
</script></body></html>""".format(title=esc(titles[src.name]), css=CSS, nav=nav,
                               body=body, pager="\n".join(pager),
                               count=len(items) - 1)
        (OUT / name).write_text(page, encoding="utf-8")
    print("built %d pages in %s" % (len(items), OUT))
    return items


class Handler(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=str(OUT), **kwargs)

    def log_message(self, fmt, *args):
        sys.stderr.write("book: " + (fmt % args) + "\n")

    def do_GET(self):
        if self.path == "/favicon.ico":
            self.send_response(204)
            self.end_headers()
            return
        if self.path in ("/", ""):
            self.path = "/index.html"
        return super().do_GET()


def serve(port):
    build()
    with socketserver.ThreadingTCPServer(("127.0.0.1", port), Handler) as httpd:
        print("X book: http://127.0.0.1:%d/" % port)
        try:
            httpd.serve_forever()
        except KeyboardInterrupt:
            pass


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("command", choices=["build", "serve"], nargs="?", default="serve")
    ap.add_argument("--port", type=int, default=9797)
    args = ap.parse_args()
    if args.command == "build":
        build()
    else:
        serve(args.port)


if __name__ == "__main__":
    main()
