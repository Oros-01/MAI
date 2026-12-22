from __future__ import annotations

import sys
import zipfile
from pathlib import Path
from xml.etree import ElementTree as ET

from docx import Document

src = Path(sys.argv[1])
dst = Path(sys.argv[2])
pages = int(sys.argv[3]) if len(sys.argv) > 3 else 46

doc = Document(src)
texts = [p.text for p in doc.paragraphs]
all_text = "\n".join(texts)
word_count = len(all_text.split())
char_count_nospace = len("".join(all_text.split()))
char_count = len(all_text)
line_count = sum(max(1, len(t.splitlines())) for t in texts)

APP_NS = "http://schemas.openxmlformats.org/officeDocument/2006/extended-properties"
VT_NS = "http://schemas.openxmlformats.org/officeDocument/2006/docPropsVTypes"
ET.register_namespace("", APP_NS)
ET.register_namespace("vt", VT_NS)

with zipfile.ZipFile(src, "r") as zin:
    entries = [(zi, zin.read(zi.filename)) for zi in zin.infolist()]

new_entries = []
for zi, data in entries:
    if zi.filename == "docProps/app.xml":
        root = ET.fromstring(data)
        values = {
            "TotalTime": "0",
            "Pages": str(pages),
            "Words": str(word_count),
            "Characters": str(char_count_nospace),
            "Lines": str(line_count),
            "Paragraphs": str(len(texts)),
            "CharactersWithSpaces": str(char_count),
        }
        for key, value in values.items():
            node = root.find(f"{{{APP_NS}}}{key}")
            if node is not None:
                node.text = value
        data = ET.tostring(root, encoding="utf-8", xml_declaration=True)
    new_entries.append((zi, data))

with zipfile.ZipFile(dst, "w") as zout:
    for zi, data in new_entries:
        info = zipfile.ZipInfo(zi.filename, date_time=zi.date_time)
        info.compress_type = zipfile.ZIP_DEFLATED
        info.external_attr = zi.external_attr
        zout.writestr(info, data)

with zipfile.ZipFile(dst, "r") as check:
    assert check.testzip() is None

print(f"Finalized {dst} ({dst.stat().st_size} bytes)")
print(f"pages={pages}, words={word_count}, chars_no_spaces={char_count_nospace}, chars_with_spaces={char_count}, lines~={line_count}, paragraphs={len(texts)}")
