from __future__ import annotations
import sys, json, zipfile
from pathlib import Path
from docx import Document
from docx.oxml.ns import qn
from docx.text.paragraph import Paragraph
from docx.table import Table

src = Path(sys.argv[1])
out = Path(sys.argv[2])
d = Document(src)
lines = []
lines.append(f"FILE {src.name}; paragraphs={len(d.paragraphs)} tables={len(d.tables)} sections={len(d.sections)} inline_shapes={len(d.inline_shapes)}")
pi = ti = 0
for child in d.element.body.iterchildren():
    if child.tag == qn('w:p'):
        p = Paragraph(child, d)
        txt = p.text.replace('\n', '\\n').replace('\t', '\\t')
        has_drawing = bool(child.findall('.//' + qn('w:drawing')))
        special = []
        if has_drawing: special.append('DRAWING')
        if child.findall('.//' + qn('w:br')):
            special.append('BR:' + ','.join((b.get(qn('w:type')) or 'line') for b in child.findall('.//' + qn('w:br'))))
        if child.findall('.//' + qn('w:fldSimple')) or child.findall('.//' + qn('w:instrText')):
            special.append('FIELD')
        if child.findall('.//' + qn('w:hyperlink')):
            special.append('HYPERLINK')
        if child.findall('.//' + qn('w:footnoteReference')) or child.findall('.//' + qn('w:endnoteReference')):
            special.append('NOTE')
        if child.findall('.//' + qn('w:commentReference')):
            special.append('COMMENT')
        lines.append(f"P{pi:04} [{p.style.name}] {' '.join(special)} {txt!r}")
        pi += 1
    elif child.tag == qn('w:tbl'):
        t = Table(child, d)
        lines.append(f"TABLE{ti} rows={len(t.rows)} cols={len(t.columns)} style={t.style.name if t.style else None}")
        for ri, row in enumerate(t.rows):
            vals = []
            for ci, c in enumerate(row.cells):
                vals.append(c.text.replace('\n', '\\n').replace('\t', '\\t'))
            lines.append(f"  R{ri}: " + ' || '.join(vals))
        ti += 1
    elif child.tag == qn('w:sectPr'):
        lines.append('<sectPr>')
    else:
        lines.append(f"OTHER {child.tag}")
out.write_text('\n'.join(lines), encoding='utf-8')

# Package inventory
lines = ["PACKAGE INVENTORY"]
with zipfile.ZipFile(src) as z:
    for zi in z.infolist():
        if zi.is_dir(): continue
        lines.append(f"{zi.file_size:>10} compressed={zi.compress_size:>10} {zi.filename}")
out.with_suffix('.package.txt').write_text('\n'.join(lines), encoding='utf-8')
print(out)
