from __future__ import annotations

import sys
from copy import deepcopy
from datetime import datetime, timezone
from pathlib import Path

from docx import Document
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Inches, Pt, RGBColor
from PIL import Image

from cpp_highlight import tokenize_cpp

ROOT = Path(__file__).resolve().parent.parent
WORK = ROOT / "_graph_report_work"
SRC_REPORT = Path(r"C:\Users\mrtim\Desktop\Otchyot34grafy.docx")
OUT = Path(sys.argv[1]) if len(sys.argv) > 1 else WORK / "report_candidate.docx"
CODE_ROOT = ROOT / "Graph's Theory"
DEMO = WORK / "lr2_demo"
CONSOLE = WORK / "console"

doc = Document(SRC_REPORT)


def replace_text(paragraph, text: str) -> None:
    """Replace text of an existing paragraph while keeping its paragraph/run formatting."""
    runs = paragraph.runs
    if not runs:
        paragraph.add_run(text)
        return
    runs[0].text = text
    for run in runs[1:]:
        run._r.getparent().remove(run._r)


# ---------------------------------------------------------------------------
# 1. Title and assignment: localise the classmate's version to variant 13 (bbbb)
# ---------------------------------------------------------------------------
assert len(doc.paragraphs) == 1712
replace_text(
    doc.paragraphs[9],
    "На темы: «Реализация класса графа с алгоритмами нахождения расстояния между вершинами "
    "и остовного дерева; Реализация алгоритмов поиска максимального потока в сети, "
    "A* с эвристикой Чебышева, проверки двудольности графа и поиска паросочетаний.»",
)
replace_text(
    doc.paragraphs[42],
    "Вариант №13 (bbbb):\n1. Хранение графа во входном файле: файл со списками смежности",
)
replace_text(
    doc.paragraphs[43],
    "2. Метод хранения графа в классе: в виде матрицы смежности",
)
replace_text(
    doc.paragraphs[44],
    "3. Алгоритм нахождения расстояния между вершинами: Беллмана-Форда",
)
replace_text(doc.paragraphs[45], "4. Алгоритм нахождения остовного дерева: Прима")
replace_text(
    doc.paragraphs[54],
    "\tГраф задаётся матрицей пропускных способностей.",
)
replace_text(
    doc.paragraphs[64],
    "Реализовать следующие алгоритмы: Дейкстра и A* (с эвристикой Чебышева).",
)
replace_text(
    doc.paragraphs[72],
    "\tВходной файл: граф, заданный матрицей смежности или списком рёбер",
)

# ---------------------------------------------------------------------------
# 2. Remove the classmate's code, screenshots and test outputs; keep only the
#    university template, the title page and the assignment section.
# ---------------------------------------------------------------------------
body = doc.element.body
p81 = doc.paragraphs[81]._p  # heading "Код алгоритмов" for the first work
for child in list(p81.itersiblings()):
    if child.tag != qn("w:sectPr"):
        body.remove(child)

# Drop every image of the old report except the MAI logo (rId6).
for rId, rel in list(doc.part.rels.items()):
    if rel.reltype.endswith("/image") and rId != "rId6":
        doc.part.drop_rel(rId)
assert len(doc.paragraphs) == 82
assert len(doc.inline_shapes) == 0  # the logo is anchored/floating, not inline

# ---------------------------------------------------------------------------
# 3. Helpers for the new content
# ---------------------------------------------------------------------------
XML_SPACE = "{http://www.w3.org/XML/1998/namespace}space"
CODE_BG = "121314"
CODE_DEFAULT = "D4D4D4"
CODE_PT = 8.0


def make_code_rpr(color: str, bold: bool = False):
    rpr = OxmlElement("w:rPr")
    fonts = OxmlElement("w:rFonts")
    for attr in ("w:ascii", "w:hAnsi", "w:cs", "w:eastAsia"):
        fonts.set(qn(attr), "Consolas")
    rpr.append(fonts)
    if bold:
        rpr.append(OxmlElement("w:b"))
    col = OxmlElement("w:color")
    col.set(qn("w:val"), color)
    rpr.append(col)
    sz = OxmlElement("w:sz")
    sz.set(qn("w:val"), str(int(round(CODE_PT * 2))))
    rpr.append(sz)
    szcs = OxmlElement("w:szCs")
    szcs.set(qn("w:val"), str(int(round(CODE_PT * 2))))
    rpr.append(szcs)
    return rpr


def make_code_ppr():
    ppr = OxmlElement("w:pPr")
    shd = OxmlElement("w:shd")
    shd.set(qn("w:val"), "clear")
    shd.set(qn("w:color"), "auto")
    shd.set(qn("w:fill"), CODE_BG)
    ppr.append(shd)
    spacing = OxmlElement("w:spacing")
    spacing.set(qn("w:line"), "210")
    spacing.set(qn("w:lineRule"), "atLeast")
    ppr.append(spacing)
    rpr = OxmlElement("w:rPr")
    fonts = OxmlElement("w:rFonts")
    fonts.set(qn("w:ascii"), "Consolas")
    fonts.set(qn("w:hAnsi"), "Consolas")
    fonts.set(qn("w:cs"), "Consolas")
    fonts.set(qn("w:eastAsia"), "Consolas")
    rpr.append(fonts)
    col = OxmlElement("w:color")
    col.set(qn("w:val"), "BBBEBF")
    rpr.append(col)
    sz = OxmlElement("w:sz")
    sz.set(qn("w:val"), str(int(round(CODE_PT * 2))))
    rpr.append(sz)
    szcs = OxmlElement("w:szCs")
    szcs.set(qn("w:val"), str(int(round(CODE_PT * 2))))
    rpr.append(szcs)
    ppr.append(rpr)
    return ppr


CODE_PPR = make_code_ppr()
sectPr = body.find(qn("w:sectPr"))


def add_code_line(line: str) -> None:
    p = OxmlElement("w:p")
    p.append(deepcopy(CODE_PPR))
    tokens = tokenize_cpp(line)
    if not tokens:
        tokens = [(CODE_DEFAULT, "")]
    for color, text in tokens:
        r = OxmlElement("w:r")
        r.append(make_code_rpr(color))
        t = OxmlElement("w:t")
        t.set(XML_SPACE, "preserve")
        t.text = text
        r.append(t)
        p.append(r)
    sectPr.addprevious(p)


def add_file_label(label: str) -> None:
    p = doc.add_paragraph()
    pf = p.paragraph_format
    pf.space_before = Pt(8)
    pf.space_after = Pt(2)
    pf.line_spacing = 1.0
    pf.keep_with_next = True
    r = p.add_run(label)
    r.bold = True
    r.font.name = "Consolas"
    r.font.size = Pt(11)
    r.font.color.rgb = RGBColor(0x1F, 0x4E, 0x79)
    rpr = r._element.get_or_add_rPr()
    rpr.rFonts.set(qn("w:hAnsi"), "Consolas")
    rpr.rFonts.set(qn("w:cs"), "Consolas")
    rpr.rFonts.set(qn("w:eastAsia"), "Consolas")


def add_code_file(relative: str, label: str | None = None) -> None:
    path = CODE_ROOT / relative
    text = path.read_text(encoding="utf-8-sig")
    lines = text.splitlines()
    add_file_label(label or f"Файл {path.name}")
    for line in lines:
        add_code_line(line)


def add_title(text: str, new_page: bool = False):
    p = doc.add_paragraph(text, style="Title")
    if new_page:
        p.paragraph_format.page_break_before = True
    return p


def add_prose(
    text: str = "",
    *,
    bold: bool = False,
    italic: bool = False,
    before: float | None = None,
    after: float | None = None,
    keep_next: bool = False,
):
    p = doc.add_paragraph()
    pf = p.paragraph_format
    if before is not None:
        pf.space_before = Pt(before)
    if after is not None:
        pf.space_after = Pt(after)
    if keep_next:
        pf.keep_with_next = True
    if text:
        r = p.add_run(text)
        r.bold = bold
        r.italic = italic
    return p


def add_subheading(text: str):
    return add_prose(text, bold=True, before=10, after=2, keep_next=True)


def add_mono_block(text: str, size: float = 9.5, after: float = 4) -> None:
    lines = text.split("\n")
    while lines and not lines[-1].strip():
        lines.pop()
    for i, line in enumerate(lines):
        p = doc.add_paragraph()
        pf = p.paragraph_format
        pf.space_before = Pt(0)
        pf.space_after = Pt(0)
        pf.line_spacing = 1.0
        pf.keep_together = True
        pf.keep_with_next = i < len(lines) - 1
        if i == len(lines) - 1 and after:
            pf.space_after = Pt(after)
        r = p.add_run(line if line else " ")
        r.font.name = "Consolas"
        r.font.size = Pt(size)
        rpr = r._element.get_or_add_rPr()
        rpr.rFonts.set(qn("w:hAnsi"), "Consolas")
        rpr.rFonts.set(qn("w:cs"), "Consolas")
        rpr.rFonts.set(qn("w:eastAsia"), "Consolas")


def add_console_image(filename: str) -> None:
    path = CONSOLE / filename
    with Image.open(path) as im:
        wpx, hpx = im.size
    # About 180 px per inch gives ~10 pt terminal text. Tall shots are capped at 8 in.
    width = min(6.5, wpx / 180.0, 8.0 * wpx / hpx)
    doc.add_picture(str(path), width=Inches(width))
    p = doc.paragraphs[-1]
    p.paragraph_format.space_before = Pt(2)
    p.paragraph_format.space_after = Pt(6)
    p.paragraph_format.line_spacing = 1.0


def read_ascii_numbers(relative: str) -> str:
    text = (DEMO / "data" / relative).read_text(encoding="utf-8-sig")
    rows = []
    for raw in text.splitlines():
        row = raw.split("#", 1)[0].strip()
        if row:
            rows.append(row)
    return "\n".join(rows)


# ---------------------------------------------------------------------------
# 4. WORK 1: the student's current LR_1 sources, then test transcript panels
# ---------------------------------------------------------------------------
add_code_file("LR_1/graph.h", "Файл graph.h — объявление класса Graph")
add_code_file("LR_1/graph.cpp", "Файл graph.cpp — реализация класса Graph и чтение графа")
add_code_file("LR_1/graph_algo.cpp", "Файл graph_algo.cpp — связность, Беллман-Форд, Прим")
add_code_file("LR_1/main.cpp", "Файл main.cpp — консольное меню")

add_title("Тесты", new_page=True)
add_prose(
    "Все приведённые ниже результаты получены при запуске lr1.exe, собранной из исходных "
    "файлов этой работы. Использованы data/graph1.txt (неориентированный граф: 6 вершин, "
    "8 рёбер) и data/graph2.txt (ориентированный граф: 5 вершин, 7 дуг).",
    after=6,
)

add_prose("Создание пустого графа и вывод пустых списков вершин и рёбер", keep_next=True)
add_console_image("lr1_01_empty.png")

add_prose("Добавление вершин 1–4", keep_next=True)
add_console_image("lr1_02_add_vertices.png")

add_prose(
    "Добавление рёбер, вывод инцидентных рёбер, проверка связности и остовное дерево",
    keep_next=True,
)
add_console_image("lr1_03_add_edges.png")

add_prose(
    "Загрузка data/graph1.txt, вывод вершин и рёбер, поиск инцидентных рёбер, "
    "проверка наличия и веса ребра",
    keep_next=True,
)
add_console_image("lr1_04_load_and_print.png")

add_prose(
    "Удаление ребра 3–5, затем вершины 4; получились две компоненты связности",
    keep_next=True,
)
add_console_image("lr1_05_remove.png")

add_prose(
    "Проверка связности, кратчайший путь, расстояния от вершины 1 и минимальное остовное дерево",
    keep_next=True,
)
add_console_image("lr1_06_algorithms.png")

add_prose(
    "Ориентированный граф data/graph2.txt: список дуг, расстояния, кратчайший путь; "
    "после добавления изолированной вершины 7 — две компоненты слабой связности",
    keep_next=True,
)
add_console_image("lr1_07_directed.png")

add_subheading("Краткие итоги по работе 1")
add_prose(
    "• Пустой граф выводится без вершин и рёбер. После добавления вершин 1–4, рёбер "
    "1–2 (7), 2–3 (4) и 3–4 (9) программа вывела связный граф и его остовное дерево "
    "суммарного веса 20.",
)
add_prose(
    "• Для data/graph1.txt найдены восемь рёбер. Ребро 4–5 существует и имеет вес 2, "
    "ребра 1–6 нет. После удаления ребра 3–5 и вершины 4 осталось 5 вершин и 4 ребра; "
    "компоненты связности — {1, 2, 3} и {5, 6}.",
)
add_prose(
    "• Для data/graph1.txt кратчайший путь 1 → 6 имеет длину 13 и проходит через вершины "
    "1 → 3 → 5 → 6. Расстояния от вершины 1: 0, 3, 2, 8, 10, 13. Минимальное остовное "
    "дерево имеет суммарный вес 13 (рёбра 1–3, 3–2, 2–4, 4–5, 5–6).",
)
add_prose(
    "• Для ориентированного data/graph2.txt кратчайший путь 1 → 5 имеет длину 6 и проходит "
    "через вершины 1 → 2 → 5. После добавления вершины 7 без дуг программа выделила "
    "компоненты слабой связности {1, 2, 3, 4, 5} и {7}.",
)

# ---------------------------------------------------------------------------
# 5. WORK 2: the student's current LR_2 sources
# ---------------------------------------------------------------------------
add_title("Работа 2", new_page=True)
add_title("Код алгоритмов")
add_code_file("LR_2/core.h", "Файл core.h — структуры данных и объявления функций")
add_code_file("LR_2/core.cpp", "Файл core.cpp — чтение входных файлов")
add_code_file("LR_2/algo.cpp", "Файл algo.cpp — Форд-Фалкерсон, Дейкстра/A*, Кун")
add_code_file("LR_2/main.cpp", "Файл main.cpp — аргументы командной строки, вывод, меню")

# ---------------------------------------------------------------------------
# 6. WORK 2 tests: actual results of the compiled current code on data/*
# ---------------------------------------------------------------------------
add_title("Тесты", new_page=True)
add_prose(
    "Контрольный запуск выполнен для lr2.exe, собранного из приведённых исходных файлов, "
    "на входных данных из каталога data. Время работы измеряется программой при каждом "
    "запуске и поэтому может немного отличаться; ниже приведены значения контрольного запуска.",
    after=4,
)

# --- Part 1 ---------------------------------------------------------------
add_subheading("Часть 1. Максимальный поток (Форд–Фалкерсон, версия с поиском пути в ширину)")
add_prose("Вход (data/net.txt — матрица пропускных способностей, первая строка — источник 1 и сток 6):")
add_mono_block(read_ascii_numbers("net.txt"))
add_prose("Ожидание: максимальный поток из вершины 1 в вершину 6 равен 23.")
add_prose("Выполнение:", keep_next=True)
add_console_image("lr2_01_flow.png")
add_prose("Результат (out_flow.txt):", keep_next=True)
add_mono_block((DEMO / "out_flow.txt").read_text(encoding="utf-8-sig"))
add_prose(
    "Получен максимальный поток 23. Из источника выходит 12 + 11 = 23 единицы потока, "
    "в сток входит 19 + 4 = 23. Для каждой дуги поток не превышает пропускную способность.",
    before=2,
)

# --- Part 2 ---------------------------------------------------------------
add_subheading("Часть 2. Дейкстра и A* с эвристикой Чебышева")
add_prose(
    "Тест 2.1. Малая карта 8 × 8 (data/map.txt): начало (1, 1), конец (8, 8). "
    "Нули — непроходимые клетки; координаты в запуске нумеруются с единицы.",
    bold=True,
    before=6,
    keep_next=True,
)
add_prose("Вход:", keep_next=True)
add_mono_block(read_ascii_numbers("map.txt"))
add_prose(
    "Ожидание: оба алгоритма находят путь одинаковой минимальной длины и просматривают "
    "одинаковое число клеток (на маленькой карте эвристика не даёт выигрыша)."
)
add_prose("Выполнение:", keep_next=True)
add_console_image("lr2_02_path_small.png")
add_prose("Результат (out_path_small.txt):", keep_next=True)
add_mono_block((DEMO / "out_path_small.txt").read_text(encoding="utf-8-sig"))

add_prose(
    "Тест 2.2. Большая карта 20 × 20 (data/map_big.txt): начало (1, 1), конец (20, 20). "
    "Всего 400 клеток, из них 24 стены (высота 0).",
    bold=True,
    before=6,
    keep_next=True,
)
add_prose(
    "Ожидание: Дейкстра и A* находят путь одинаковой минимальной длины; за счёт эвристики "
    "Чебышева A* просматривает меньше клеток."
)
add_prose("Выполнение:", keep_next=True)
add_console_image("lr2_03_path_big.png")
add_prose("Результат (out_path_big.txt):", keep_next=True)
add_mono_block((DEMO / "out_path_big.txt").read_text(encoding="utf-8-sig"))
add_prose(
    "Вывод. На малой карте 8 × 8 оба алгоритма нашли путь длины 19 и просмотрели 96.875% "
    "клеток (62 из 64). На большой карте 20 × 20 длина пути у обоих также совпала и равна 30: "
    "Дейкстра просмотрела 94% клеток (376 из 400), а A* с эвристикой Чебышева — 62.25% "
    "(249 из 400). Следовательно, эвристика не изменила оптимальную длину пути, но сократила "
    "число просмотренных клеток. Время выполнения в контрольном запуске: для карты 8 × 8 — "
    "0.0063 мс у Дейкстры и 0.005 мс у A*; для карты 20 × 20 — 0.0304 мс и 0.0248 мс соответственно.",
    before=2,
)

# --- Part 3 ---------------------------------------------------------------
add_subheading("Часть 3. Двудольность и максимальное паросочетание")
add_prose(
    "Тест 3.1. Двудольный граф (data/bip.txt, матрица смежности).", bold=True, before=6, keep_next=True
)
add_prose("Вход:", keep_next=True)
add_mono_block(read_ascii_numbers("bip.txt"))
add_prose("Ожидание: граф двудольный, размер максимального паросочетания равен 3.")
add_prose("Выполнение:", keep_next=True)
add_console_image("lr2_04_match_yes.png")
add_prose("Результат (out_match.txt):", keep_next=True)
add_mono_block((DEMO / "out_match.txt").read_text(encoding="utf-8-sig"))

add_prose(
    "Тест 3.2. Недвудольный граф (data/bip_not.txt, список рёбер).",
    bold=True,
    before=6,
    keep_next=True,
)
add_prose("Вход:", keep_next=True)
add_mono_block(read_ascii_numbers("bip_not.txt"))
add_prose("Ожидание: граф не является двудольным, так как содержит нечётный цикл 1–2–3–1.")
add_prose("Выполнение:", keep_next=True)
add_console_image("lr2_05_match_no.png")
add_prose("Результат (out_match_not.txt):", keep_next=True)
add_mono_block((DEMO / "out_match_not.txt").read_text(encoding="utf-8-sig"))
add_prose(
    "Вывод. Для матрицы смежности программа подтвердила двудольность графа и нашла три "
    "паросочетания: 1–4, 3–5 и 2–6. Для нечётного цикла 1–2–3–1 программа вывела ответ «нет»; "
    "для недвудольного графа паросочетание не ищется и в файл не выводится.",
    before=2,
)

# ---------------------------------------------------------------------------
# 7. Document properties and save
# ---------------------------------------------------------------------------
now = datetime.now(timezone.utc)
cp = doc.core_properties
cp.author = "Орос Т.И."
cp.last_modified_by = "Орос Т.И."
cp.title = "Лабораторные работы №1, 2 по теории графов"
cp.subject = "Теория графов, вариант №13 (bbbb)"
cp.keywords = "теория графов; вариант 13; bbbb; C++"
cp.comments = ""
cp.category = ""
cp.created = now
cp.modified = now
cp.revision = 1
doc.save(OUT)
print(f"Saved {OUT} ({OUT.stat().st_size} bytes)")
print(f"Paragraphs: {len(doc.paragraphs)}; inline images: {len(doc.inline_shapes)}; sections: {len(doc.sections)}")
