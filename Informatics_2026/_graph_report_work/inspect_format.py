from __future__ import annotations
import sys
from pathlib import Path
from docx import Document
from docx.oxml.ns import qn
from lxml import etree

src = Path(sys.argv[1])
dst = Path(sys.argv[2])
d = Document(src)


def xml(el, n=2400):
    if el is None:
        return "None"
    s = etree.tostring(el, encoding="unicode")
    s = s.replace("{http://schemas.openxmlformats.org/wordprocessingml/2006/main}", "w:")
    return s[:n]


out = []
for i, p in enumerate(d.paragraphs):
    pf = p.paragraph_format
    out.append(f"\n--- P{i} [{p.style.name}] text={p.text[:100]!r} align={pf.alignment} first={pf.first_line_indent} left={pf.left_indent} right={pf.right_indent} before={pf.space_before} after={pf.space_after} line={pf.line_spacing} keepNext={pf.keep_with_next} keepLines={pf.keep_together} pageBefore={pf.page_break_before}")
    out.append(" pPr: " + xml(p._p.pPr))
    for j, r in enumerate(p.runs[:8]):
        out.append(f"  run{j}: {r.text[:100]!r} bold={r.bold} italic={r.italic} font={r.font.name} super={r.font.superscript} sz={r.font.size} color={r.font.color.rgb if r.font.color else None}")
        out.append("   rPr: " + xml(r._r.rPr, 1200))
    if len(p.runs) > 8:
        out.append("  runs total " + str(len(p.runs)))

s = d.sections[0]
out.append("\nSECTION\n" + str((s.page_width, s.page_height, s.top_margin, s.bottom_margin, s.left_margin, s.right_margin, s.header_distance, s.footer_distance, s.start_type)))
out.append(xml(s._sectPr, 5000))
out.append("\nSTYLES DOC DEFAULTS\n" + xml(d.styles.element.find(qn("w:docDefaults")), 3000))
for name in ["Normal", "Title", "Subtitle", "List Paragraph"]:
    st = d.styles[name]
    out.append("\nSTYLE " + name + "\n" + xml(st.element, 3500))
out.append("\nCORE PROPS")
for a in ["author", "last_modified_by", "title", "subject", "comments", "created", "modified", "category", "identifier", "version", "language", "revision"]:
    out.append(f"{a}: {getattr(d.core_properties, a)!r}")
dst.write_text("\n".join(out), encoding="utf-8")
print(dst)
