"""Render console transcripts (captured from the student's programs) as PNG panels."""
from __future__ import annotations

import textwrap
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

FONT_REGULAR = r"C:\Windows\Fonts\consola.ttf"
FONT_BOLD = r"C:\Windows\Fonts\consolab.ttf"


def wrap_console_line(line: str, width: int) -> list[str]:
    if len(line) <= width:
        return [line]
    return textwrap.wrap(
        line,
        width=width,
        subsequent_indent="    ",
        replace_whitespace=False,
        drop_whitespace=False,
        break_long_words=True,
        break_on_hyphens=False,
    ) or [""]


def render_console(
    lines: list[str],
    out_path: Path,
    *,
    max_cols: int = 96,
    font_size: int = 28,
) -> Path:
    out_path.parent.mkdir(parents=True, exist_ok=True)
    wrapped: list[str] = []
    for line in lines:
        wrapped.extend(wrap_console_line(line.rstrip(), max_cols))

    font = ImageFont.truetype(FONT_REGULAR, font_size)
    font_bold = ImageFont.truetype(FONT_BOLD, font_size)
    line_h = int(round(font_size * 1.34))
    pad_x, pad_y = 26, 24

    # Measure on a scratch image, then draw onto the correctly-sized canvas.
    scratch = Image.new("RGB", (10, 10), "#0C0C0C")
    measure = ImageDraw.Draw(scratch)
    widths = []
    for i, line in enumerate(wrapped):
        f = font_bold if (i == 0 and not line.startswith("Ваш выбор:")) else font
        widths.append(int(measure.textlength(line, font=f)))
    content_w = max(widths, default=0)
    width = content_w + pad_x * 2
    height = len(wrapped) * line_h + pad_y * 2 - int(font_size * 0.20)

    img = Image.new("RGB", (width, height), "#0C0C0C")
    draw = ImageDraw.Draw(img)
    for i, line in enumerate(wrapped):
        f = font_bold if i == 0 else font
        color = "#FFFFFF" if (i == 0 and not line.startswith("Ваш выбор:")) else "#D4D4D4"
        # Prompt lines are shown in the accent colour used by modern terminals.
        if i > 0 and line.startswith(">"):
            color = "#4FC1FF"
        y = pad_y + i * line_h
        draw.text((pad_x, y), line, font=f, fill=color)
    img.save(out_path, format="PNG", optimize=True)
    return out_path


def build_lr1_panels(out_dir: Path) -> list[Path]:
    """Fragments of the actual interactive runs, with the entered keys echoed."""
    panels: list[tuple[str, list[str]]] = []

    panels.append(
        (
            "lr1_01_empty.png",
            [
                "Программа для работы с графом.",
                "",
                "================= МЕНЮ =================",
                " 1 - создать пустой граф",
                " 2 - считать граф из файла",
                " 3 - вывести список всех вершин",
                " 4 - вывести список всех рёбер",
                " 5 - вывести рёбра, связанные с вершиной",
                " 6 - проверить наличие ребра и узнать его вес",
                " 7 - удалить вершину",
                " 8 - удалить ребро",
                " 9 - проверить связность и вывести компоненты",
                "10 - добавить вершину",
                "11 - добавить ребро",
                "12 - кратчайший путь между двумя вершинами (Беллман-Форд)",
                "13 - расстояния от вершины до всех (Беллман-Форд)",
                "14 - минимальное остовное дерево (Прим)",
                " 0 - выход",
                "Ваш выбор: 1",
                "Граф ориентированный? (1 - да, 0 - нет): 0",
                "Создан пустой неориентированный граф.",
                "",
                "Ваш выбор: 3",
                "В графе нет вершин.",
                "",
                "Ваш выбор: 4",
                "В графе нет рёбер.",
                "",
                "Ваш выбор: 0",
                "Работа завершена.",
            ],
        )
    )

    panels.append(
        (
            "lr1_02_add_vertices.png",
            [
                "Ваш выбор: 10",
                "Номер новой вершины: 1",
                "Вершина 1 добавлена.",
                "",
                "Ваш выбор: 10",
                "Номер новой вершины: 2",
                "Вершина 2 добавлена.",
                "",
                "Ваш выбор: 10",
                "Номер новой вершины: 3",
                "Вершина 3 добавлена.",
                "",
                "Ваш выбор: 10",
                "Номер новой вершины: 4",
                "Вершина 4 добавлена.",
                "",
                "Ваш выбор: 3",
                "Всего вершин: 4",
                "Вершины: 1 2 3 4 ",
                "",
                "Ваш выбор: 0",
                "Работа завершена.",
            ],
        )
    )

    panels.append(
        (
            "lr1_03_add_edges.png",
            [
                "Ваш выбор: 11",
                "Номер первой вершины: 1",
                "Номер второй вершины: 2",
                "Вес ребра: 7",
                "Ребро 1 - 2 (вес 7) добавлено.",
                "",
                "Ваш выбор: 11",
                "Номер первой вершины: 2",
                "Номер второй вершины: 3",
                "Вес ребра: 4",
                "Ребро 2 - 3 (вес 4) добавлено.",
                "",
                "Ваш выбор: 11",
                "Номер первой вершины: 3",
                "Номер второй вершины: 4",
                "Вес ребра: 9",
                "Ребро 3 - 4 (вес 9) добавлено.",
                "",
                "Ваш выбор: 4",
                "Всего рёбер: 3",
                "  1 -- 2   вес = 7",
                "  2 -- 3   вес = 4",
                "  3 -- 4   вес = 9",
                "",
                "Ваш выбор: 5",
                "Номер вершины: 2",
                "Рёбра, связанные с вершиной 2:",
                "  2 -- 1   вес = 7",
                "  2 -- 3   вес = 4",
                "",
                "Ваш выбор: 9",
                "Граф связен (одна компонента).",
                "  Компонента 1: 1 2 3 4",
                "",
                "Ваш выбор: 14",
                "Минимальное остовное дерево:",
                "  1 - 2 (вес 7)",
                "  2 - 3 (вес 4)",
                "  3 - 4 (вес 9)",
                "Суммарный вес: 20",
                "",
                "Ваш выбор: 0",
                "Работа завершена.",
            ],
        )
    )

    panels.append(
        (
            "lr1_04_load_and_print.png",
            [
                "Ваш выбор: 2",
                "Имя файла (например data/graph1.txt): data/graph1.txt",
                "Граф ориентированный? (1 - да, 0 - нет): 0",
                "Граф прочитан. Вершин: 6, рёбер: 8",
                "",
                "Ваш выбор: 3",
                "Всего вершин: 6",
                "Вершины: 1 2 3 4 5 6 ",
                "",
                "Ваш выбор: 4",
                "Всего рёбер: 8",
                "  1 -- 2   вес = 4",
                "  1 -- 3   вес = 2",
                "  2 -- 3   вес = 1",
                "  2 -- 4   вес = 5",
                "  3 -- 5   вес = 8",
                "  4 -- 5   вес = 2",
                "  4 -- 6   вес = 6",
                "  5 -- 6   вес = 3",
                "",
                "Ваш выбор: 5",
                "Номер вершины: 4",
                "Рёбра, связанные с вершиной 4:",
                "  4 -- 2   вес = 5",
                "  4 -- 5   вес = 2",
                "  4 -- 6   вес = 6",
                "",
                "Ваш выбор: 6",
                "Номер первой вершины: 4",
                "Номер второй вершины: 5",
                "Ребро 4 - 5 есть, его вес = 2",
                "",
                "Ваш выбор: 6",
                "Номер первой вершины: 1",
                "Номер второй вершины: 6",
                "Ребра 1 - 6 в графе нет.",
                "",
                "Ваш выбор: 0",
                "Работа завершена.",
            ],
        )
    )

    panels.append(
        (
            "lr1_05_remove.png",
            [
                "Ваш выбор: 8",
                "Номер первой вершины: 3",
                "Номер второй вершины: 5",
                "Ребро 3 - 5 удалено.",
                "",
                "Ваш выбор: 4",
                "Всего рёбер: 7",
                "  1 -- 2   вес = 4",
                "  1 -- 3   вес = 2",
                "  2 -- 3   вес = 1",
                "  2 -- 4   вес = 5",
                "  4 -- 5   вес = 2",
                "  4 -- 6   вес = 6",
                "  5 -- 6   вес = 3",
                "",
                "Ваш выбор: 7",
                "Номер вершины для удаления: 4",
                "Вершина 4 удалена вместе со всеми её рёбрами.",
                "",
                "Ваш выбор: 3",
                "Всего вершин: 5",
                "Вершины: 1 2 3 5 6 ",
                "",
                "Ваш выбор: 4",
                "Всего рёбер: 4",
                "  1 -- 2   вес = 4",
                "  1 -- 3   вес = 2",
                "  2 -- 3   вес = 1",
                "  5 -- 6   вес = 3",
                "",
                "Ваш выбор: 9",
                "Граф НЕ связен. Компонент: 2",
                "  Компонента 1: 1 2 3",
                "  Компонента 2: 5 6",
                "",
                "Ваш выбор: 0",
                "Работа завершена.",
            ],
        )
    )

    panels.append(
        (
            "lr1_06_algorithms.png",
            [
                "Ваш выбор: 2",
                "Имя файла (например data/graph1.txt): data/graph1.txt",
                "Граф ориентированный? (1 - да, 0 - нет): 0",
                "Граф прочитан. Вершин: 6, рёбер: 8",
                "",
                "Ваш выбор: 9",
                "Граф связен (одна компонента).",
                "  Компонента 1: 1 2 3 4 5 6",
                "",
                "Ваш выбор: 12",
                "От вершины: 1",
                "До вершины: 6",
                "Длина пути: 13",
                "Путь: 1 -> 3 -> 5 -> 6",
                "",
                "Ваш выбор: 13",
                "От вершины: 1",
                "  1 -> 1 : 0",
                "  1 -> 2 : 3",
                "  1 -> 3 : 2",
                "  1 -> 4 : 8",
                "  1 -> 5 : 10",
                "  1 -> 6 : 13",
                "",
                "Ваш выбор: 14",
                "Минимальное остовное дерево:",
                "  1 - 3 (вес 2)",
                "  3 - 2 (вес 1)",
                "  2 - 4 (вес 5)",
                "  4 - 5 (вес 2)",
                "  5 - 6 (вес 3)",
                "Суммарный вес: 13",
                "",
                "Ваш выбор: 0",
                "Работа завершена.",
            ],
        )
    )

    panels.append(
        (
            "lr1_07_directed.png",
            [
                "Ваш выбор: 2",
                "Имя файла (например data/graph1.txt): data/graph2.txt",
                "Граф ориентированный? (1 - да, 0 - нет): 1",
                "Граф прочитан. Вершин: 5, дуг: 7",
                "",
                "Ваш выбор: 4",
                "Всего дуг: 7",
                "  1 -> 2   вес = 3",
                "  1 -> 3   вес = 1",
                "  2 -> 4   вес = 1",
                "  2 -> 5   вес = 3",
                "  3 -> 2   вес = 2",
                "  3 -> 4   вес = 2",
                "  4 -> 5   вес = 3",
                "",
                "Ваш выбор: 9",
                "Граф связен (одна компонента).",
                "  Компонента 1: 1 2 3 4 5",
                "",
                "Ваш выбор: 12",
                "От вершины: 1",
                "До вершины: 5",
                "Длина пути: 6",
                "Путь: 1 -> 2 -> 5",
                "",
                "Ваш выбор: 13",
                "От вершины: 1",
                "  1 -> 1 : 0",
                "  1 -> 2 : 3",
                "  1 -> 3 : 1",
                "  1 -> 4 : 3",
                "  1 -> 5 : 6",
                "",
                "Ваш выбор: 10",
                "Номер новой вершины: 7",
                "Вершина 7 добавлена.",
                "",
                "Ваш выбор: 9",
                "Граф НЕ связен. Компонент: 2",
                "  Компонента 1: 1 2 3 4 5",
                "  Компонента 2: 7",
                "",
                "Ваш выбор: 0",
                "Работа завершена.",
            ],
        )
    )

    paths = []
    for filename, lines in panels:
        paths.append(render_console(lines, out_dir / filename))
    return paths


def build_lr2_panels(out_dir: Path, run_dir: Path) -> list[Path]:
    log = (run_dir / "run_log.txt").read_text(encoding="utf-8")
    panes: list[tuple[str, list[str]]] = []
    specs = [
        ("lr2_01_flow.png", 1),
        ("lr2_02_path_small.png", 2),
        ("lr2_03_path_big.png", 3),
        ("lr2_04_match_yes.png", 4),
        ("lr2_05_match_no.png", 5),
    ]
    for filename, number in specs:
        marker = f"=== RUN {number} "
        block = log.split(marker, 1)[1].split("OUTPUT FILE:", 1)[0]
        stdout = block.split("STDOUT:\n", 1)[1].split("\nSTDERR:", 1)[0].strip("\n")
        cmd = block.split("CMD: ", 1)[1].split("\n", 1)[0]
        lines = ["> " + cmd] + stdout.rstrip().split("\n")
        panes.append((filename, lines))
    paths = []
    for filename, lines in panes:
        paths.append(render_console(lines, out_dir / filename))
    return paths


if __name__ == "__main__":
    base = Path(__file__).resolve().parent
    out = base / "console"
    for p in build_lr1_panels(out):
        print(p.name, Image.open(p).size)
    for p in build_lr2_panels(out, base / "lr2_demo"):
        print(p.name, Image.open(p).size)
