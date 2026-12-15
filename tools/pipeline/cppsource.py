"""Which lines of a C++ source file hold code, as opposed to only comments
or whitespace.

This is a small lexer, not a parser: it knows comments, string and character
literals (including raw strings) and nothing else, which is all it takes to
tell a comment from code.
"""

from __future__ import annotations

import re

_RAW_STRING_START = re.compile(r'(?:u8|u|U|L)?R"([^()\\\s]{0,16})\(')


def code_lines(text: str) -> set[int]:
    """Return the 1-based numbers of the lines that hold any code.

    A line holds code when some character on it that is not whitespace lies
    outside a comment. A line inside a multi-line string literal counts as
    code.
    """
    lines: set[int] = set()
    line = 1
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        if c == "\n":
            line += 1
            i += 1
        elif c.isspace():
            i += 1
        elif text.startswith("//", i):
            # A line comment runs to the end of the line, unless the line ends
            # in a backslash, which continues it on the next line.
            while i < n and text[i] != "\n":
                if text[i] == "\\" and i + 1 < n and text[i + 1] == "\n":
                    line += 1
                    i += 1
                i += 1
        elif text.startswith("/*", i):
            end = text.find("*/", i + 2)
            end = n if end < 0 else end + 2
            line += text.count("\n", i, end)
            i = end
        else:
            raw = _RAW_STRING_START.match(text, i)
            if raw and (i == 0 or not (text[i - 1].isalnum() or text[i - 1] == "_")):
                end = text.find(")" + raw.group(1) + '"', raw.end())
                end = n if end < 0 else end + len(raw.group(1)) + 2
                lines.update(range(line, line + text.count("\n", i, end) + 1))
                line += text.count("\n", i, end)
                i = end
            elif c in "\"'":
                lines.add(line)
                i = _skip_quoted(text, i, c)
            else:
                lines.add(line)
                i += 1
    return lines


def _skip_quoted(text: str, start: int, quote: str) -> int:
    """Return the index just past the literal that opens at `start`.

    An unterminated literal ends at the end of its line. A digit separator
    (1'000) looks like a character literal that runs to the next quote on the
    line; that only ever marks code as code, so it does no harm here.
    """
    i = start + 1
    n = len(text)
    while i < n and text[i] != "\n":
        if text[i] == "\\":
            i += 2
            continue
        if text[i] == quote:
            return i + 1
        i += 1
    return i
