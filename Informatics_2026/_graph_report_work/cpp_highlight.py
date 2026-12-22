"""Small C++ lexer for dark-theme syntax highlighting in the report."""
from __future__ import annotations

import re

DEFAULT = "D4D4D4"
KEYWORD = "569CD6"
TYPE = "4EC9B0"
FUNCTION = "DCDCAA"
STRING = "CE9178"
NUMBER = "B5CEA8"
COMMENT = "6A9955"
PREPROCESSOR = "C586C0"

KEYWORDS = {
    "alignas", "alignof", "and", "asm", "auto", "bool", "break", "case", "char",
    "class", "const", "constexpr", "const_cast", "continue", "decltype", "default",
    "delete", "do", "double", "dynamic_cast", "else", "enum", "explicit", "export",
    "extern", "false", "float", "for", "friend", "goto", "if", "inline", "int",
    "long", "mutable", "namespace", "new", "noexcept", "not", "nullptr", "operator",
    "or", "private", "protected", "public", "register", "reinterpret_cast", "return",
    "short", "signed", "sizeof", "static", "static_assert", "static_cast", "struct",
    "switch", "template", "this", "thread_local", "throw", "true", "try", "typedef",
    "typeid", "typename", "union", "unsigned", "using", "virtual", "void", "volatile",
    "wchar_t", "while",
}

TYPES = {
    "std", "vector", "string", "wstring", "ifstream", "ofstream", "fstream",
    "istringstream", "ostringstream", "stringstream", "size_t", "ptrdiff_t",
    "pair", "tuple", "queue", "priority_queue", "deque", "stack", "greater", "less",
    "chrono", "steady_clock", "duration", "milli", "numeric_limits", "LLONG_MAX",
    "Edge", "Graph", "Network", "HeightMap", "PathResult", "BipGraph", "Item",
    "size_type", "uint64_t", "int64_t", "uint32_t", "int32_t",
}

IDENT_RE = re.compile(r"[A-Za-z_$][A-Za-z0-9_$]*")
NUMBER_RE = re.compile(
    r"(?:0[xX][0-9A-Fa-f]+|\d+(?:\.\d*)?(?:[eE][+-]?\d+)?|\.\d+(?:[eE][+-]?\d+)?)[uUlLfF]*"
)


def tokenize_cpp(line: str) -> list[tuple[str, str]]:
    tokens: list[tuple[str, str]] = []

    def emit(color: str, text: str) -> None:
        if not text:
            return
        if tokens and tokens[-1][0] == color:
            tokens[-1] = (color, tokens[-1][1] + text)
        else:
            tokens.append((color, text))

    i, n = 0, len(line)
    first_nonspace = len(line) - len(line.lstrip(" \t"))
    prefix_state = first_nonspace < n and line[first_nonspace] == "#"
    include_line = False

    while i < n:
        if line.startswith("//", i):
            emit(COMMENT, line[i:])
            break
        if prefix_state and i == first_nonspace:
            m = re.match(r"#[ \t]*[A-Za-z_]+", line[i:])
            if m:
                directive = m.group(0)
                emit(PREPROCESSOR, directive)
                include_line = directive.replace(" ", "").replace("\t", "") == "#include"
                i += len(directive)
            else:
                emit(PREPROCESSOR, line[i])
                i += 1
            continue
        ch = line[i]
        if ch.isspace():
            j = i + 1
            while j < n and line[j].isspace():
                j += 1
            emit(DEFAULT, line[i:j])
            i = j
            continue
        if ch in ('"', "'"):
            quote = ch
            j = i + 1
            while j < n:
                if line[j] == "\\":
                    j += 2
                    continue
                if line[j] == quote:
                    j += 1
                    break
                j += 1
            emit(STRING, line[i:j])
            i = j
            continue
        if include_line and ch == "<":
            j = line.find(">", i + 1)
            if j != -1:
                emit(STRING, line[i:j + 1])
                i = j + 1
                continue
        if ch.isdigit() or (ch == "." and i + 1 < n and line[i + 1].isdigit()):
            m = NUMBER_RE.match(line, i)
            if m:
                emit(NUMBER, m.group(0))
                i = m.end()
                continue
        m = IDENT_RE.match(line, i)
        if m:
            word = m.group(0)
            j = m.end()
            if word in KEYWORDS:
                color = KEYWORD
            elif word in TYPES:
                color = TYPE
            else:
                k = j
                while k < n and line[k] in " \t":
                    k += 1
                if k < n and line[k] == "(":
                    color = FUNCTION
                else:
                    color = DEFAULT
            emit(color, word)
            i = j
            continue
        emit(DEFAULT, ch)
        i += 1
    return tokens


if __name__ == "__main__":
    sample = [
        'inline bool Graph::bellman_ford(int start, std::vector<long long>& dist) const { // комментарий',
        '    const double eps = 1e-9; return "строка // не комментарий";',
        '#include <vector>',
    ]
    for line in sample:
        toks = tokenize_cpp(line)
        assert "".join(t for _, t in toks) == line
        print(toks)
