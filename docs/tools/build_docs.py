#!/usr/bin/env python3
"""Makes offline HTML pages from the Markdown documentation: build_docs.py <docs folder> [<output folder>]

Every .md file becomes an .html file beside it in the output folder, README.md becomes index.html. The build runs this on
build/install/docs, where Help > Manual opens index.html. Only the Markdown used in docs/ is known: headings,
paragraphs, lists with indented contents, tables, quotes, code, pictures, links, bold, italic. Broken links to local
files are errors. No packages are needed.
"""
import html
import os
import re
import sys
from urllib.parse import unquote

STYLE = """
:root { color-scheme: light dark; --bg: #fff; --side: #f3f5f7; --text: #20262c; --dim: #5b6670; --line: #d5dbe0; --accent: #1f66a8; }
@media (prefers-color-scheme: dark) {
  :root { --bg: #1b2025; --side: #14181c; --text: #dfe4e8; --dim: #9aa5ae; --line: #353d45; --accent: #6fb1ee; } }
* { box-sizing: border-box; }
body { margin: 0; display: flex; background: var(--bg); color: var(--text); font: 16px/1.6 system-ui, sans-serif; }
nav { width: 270px; flex: none; height: 100vh; position: sticky; top: 0; overflow: auto; padding: 24px 20px;
  background: var(--side); border-right: 1px solid var(--line); font-size: 14px; }
nav a { display: block; padding: 3px 0; } nav a.here { font-weight: 600; color: var(--text); }
nav a.part { padding-left: 14px; color: var(--dim); } nav h2 { font-size: 13px; margin: 18px 0 4px; color: var(--dim); border: 0; padding: 0; }
main { flex: 1; min-width: 0; max-width: 860px; padding: 24px 40px 80px; }
a { color: var(--accent); text-decoration: none; } a:hover { text-decoration: underline; }
h1 { font-size: 30px; line-height: 1.25; } h2 { font-size: 22px; margin-top: 2em; padding-top: .4em; border-top: 1px solid var(--line); }
img { max-width: 100%; height: auto; display: block; margin: 14px 0; border: 1px solid var(--line); border-radius: 6px; }
code { font: .9em ui-monospace, Menlo, Consolas, monospace; background: var(--side); padding: .1em .35em; border-radius: 4px; }
pre { background: var(--side); border: 1px solid var(--line); border-radius: 6px; padding: 12px 16px; overflow: auto; } pre code { padding: 0; }
blockquote { margin: 16px 0; padding: 2px 16px; border-left: 4px solid var(--accent); background: var(--side); }
table { border-collapse: collapse; width: 100%; } th, td { border: 1px solid var(--line); padding: 7px 10px; text-align: left; vertical-align: top; }
li { margin: 4px 0; } footer { display: flex; justify-content: space-between; margin-top: 48px; padding-top: 16px; border-top: 1px solid var(--line); }
@media (max-width: 800px) { body { display: block; } nav { width: auto; height: auto; position: static; } main { padding: 16px; } }
"""

errors = []
row_ids = set()  # of the page being made


def slug(text):
    return re.sub(r'[^a-z0-9]+', '-', re.sub(r'[*`]', '', text).lower()).strip('-')


def target(url, page):
    """the address in the HTML pages; local files must exist"""
    if re.match(r'[a-z]+:', url) or url.startswith('#'):
        return url
    path, _, anchor = url.partition('#')
    file = os.path.normpath(os.path.join(os.path.dirname(page), unquote(path)))
    if not os.path.exists(file):
        errors.append(f'{page}: no such file: {url}')
    if path.endswith('.md'):
        path = re.sub(r'README\.md$', 'index.md', path)[:-3] + '.html'
    return path + ('#' + anchor if anchor else '')


def inline(text, page):
    kept = []

    def keep(code):
        kept.append(code)
        return f'\0{len(kept) - 1}\0'

    text = re.sub(r'`([^`]+)`', lambda m: keep(f'<code>{html.escape(m[1])}</code>'), text)
    text = html.escape(text, quote=False)
    text = re.sub(r'!\[([^\]]*)\]\(([^)]+)\)',
                  lambda m: keep(f'<img src="{target(m[2], page)}" alt="{html.escape(m[1])}">'), text)
    text = re.sub(r'\[([^\]]+)\]\(([^)]+)\)', lambda m: keep(f'<a href="{target(m[2], page)}">') + m[1] + '</a>', text)
    text = re.sub(r'\*\*(.+?)\*\*', r'<b>\1</b>', text)
    text = re.sub(r'\*(.+?)\*', r'<i>\1</i>', text)
    while '\0' in text:
        text = re.sub('\0(\\d+)\0', lambda m: kept[int(m[1])], text)
    return text


def word_ids(cell):
    """the `code` words in the first cell of a table row can be linked, in small letters: #q3map_sun"""
    anchors = ''
    for word in re.findall(r'`\W*(\w+)[^`]*`', cell):
        if word.lower() not in row_ids:
            row_ids.add(word.lower())
            anchors += f'<a id="{word.lower()}"></a>'
    return anchors


ITEM = re.compile(r'(\d+\.|-) +')


def blocks(lines, page):
    out = []
    i = 0
    while i < len(lines):
        line = lines[i]
        if not line.strip():
            i += 1
        elif line.startswith('```'):
            end = next((j for j in range(i + 1, len(lines)) if lines[j].startswith('```')), None)
            if end is None:
                errors.append(f'{page}: code block without an end')
                end = len(lines)
            out.append('<pre><code>' + html.escape('\n'.join(lines[i + 1:end])) + '</code></pre>')
            i = end + 1
        elif m := re.match(r'(#+) (.*)', line):
            level = len(m[1])
            out.append(f'<h{level} id="{slug(m[2])}">{inline(m[2], page)}</h{level}>')
            i += 1
        elif line.startswith('>'):
            quote = []
            while i < len(lines) and lines[i].startswith('>'):
                quote.append(re.sub(r'^> ?', '', lines[i]))
                i += 1
            out.append('<blockquote>' + blocks(quote, page) + '</blockquote>')
        elif line.startswith('|'):
            rows = []
            while i < len(lines) and lines[i].startswith('|'):
                rows.append([c.strip() for c in lines[i].strip().strip('|').split('|')])
                i += 1
            cells = lambda row, tag: '<tr>' + ''.join(f'<{tag}>{inline(c, page)}</{tag}>' for c in row) + '</tr>'
            body = [cells(r, 'td').replace('<td>', '<td>' + word_ids(r[0]), 1) for r in rows[2:]]
            out.append('<table>' + cells(rows[0], 'th') + ''.join(body) + '</table>')
        elif m := ITEM.match(line):
            tag = 'ul' if m[1] == '-' else 'ol'
            start = f' start="{m[1][:-1]}"' if m[1] not in ('-', '1.') else ''  # goes on after a picture or a note
            items = []
            while i < len(lines) and (m := ITEM.match(lines[i])) and (m[1] == '-') == (tag == 'ul'):
                indent = len(m[0])
                item = [lines[i][indent:]]
                i += 1
                while i < len(lines) and (not lines[i].strip() or lines[i].startswith('  ')):
                    item.append(re.sub(r'^ {1,%d}' % indent, '', lines[i]))
                    i += 1
                content = blocks(item, page)
                items.append('<li>' + re.sub(r'^<p>(.*?)</p>', r'\1', content, count=1, flags=re.S) + '</li>')
            out.append(f'<{tag}{start}>' + ''.join(items) + f'</{tag}>')
        else:
            text = []
            while i < len(lines) and lines[i].strip() and not re.match(r'```|#+ |>|\|', lines[i]) \
                    and not (text and ITEM.match(lines[i])):
                text.append(lines[i].strip())
                i += 1
            out.append('<p>' + inline(' '.join(text), page) + '</p>')
    return '\n'.join(out)


def read(page):
    with open(page, encoding='utf-8') as f:
        return f.read().split('\n')


def title(page):
    return next((l[2:] for l in read(page) if l.startswith('# ')), os.path.basename(page))


def html_name(page):
    return re.sub(r'README\.md$', 'index.md', page)[:-3] + '.html'


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    source = os.path.abspath(sys.argv[1])
    output = os.path.abspath(sys.argv[2]) if len(sys.argv) == 3 else source
    home = os.path.join(source, 'README.md')

    # the pages in the order of the links in README.md, by its headings
    contents = []
    for line in read(home):
        if line.startswith('## '):
            contents.append((line[3:], []))
        for link in re.findall(r'\]\(([^)#]+\.md)\)', line):
            page = os.path.normpath(os.path.join(source, link))
            if contents and os.path.exists(page):
                contents[-1][1].append(page)
    order = [page for _, pages in contents for page in pages]
    everything = [os.path.join(d, f) for d, _, files in os.walk(source) for f in files if f.endswith('.md')]
    errors.extend(f'{page}: not linked in README.md' for page in everything if page != home and page not in order)

    for page in [home] + order:
        link = lambda other: os.path.relpath(html_name(other), os.path.dirname(page)).replace(os.sep, '/')
        nav = f'<a href="{link(home)}"{" class=here" if page == home else ""}>Radiant documentation</a>'
        for heading, pages in contents:
            if pages:
                nav += f'<h2>{html.escape(heading)}</h2>'
            for other in pages:
                nav += f'<a href="{link(other)}"{" class=here" if page == other else ""}>{inline(title(other), other)}</a>'
                if page == other:
                    nav += ''.join(f'<a class=part href="#{slug(l[3:])}">{inline(l[3:], page)}</a>'
                                   for l in read(page) if l.startswith('## '))
        row_ids.clear()
        row_ids.update(slug(l.lstrip('# ')) for l in read(page) if l.startswith('#'))  # headings come first
        body = blocks(read(page), page)
        if page in order:
            at = order.index(page)
            before = order[at - 1] if at > 0 else home
            after = order[at + 1] if at + 1 < len(order) else None
            body += f'<footer><a href="{link(before)}">&larr; {inline(title(before), before)}</a>'
            body += f'<a href="{link(after)}">{inline(title(after), after)} &rarr;</a>' if after else ''
            body += '</footer>'
        file = os.path.join(output, os.path.relpath(html_name(page), source))
        os.makedirs(os.path.dirname(file), exist_ok=True)
        with open(file, 'w', encoding='utf-8') as f:
            f.write(f'<!DOCTYPE html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n'
                    f'<meta name="viewport" content="width=device-width">\n<title>{html.escape(title(page))}</title>\n'
                    f'<style>{STYLE}</style>\n</head>\n<body>\n<nav>{nav}</nav>\n<main>\n{body}\n</main>\n</body>\n</html>\n')
    if errors:
        sys.exit('\n'.join(errors))


main()
