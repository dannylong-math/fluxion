"""A small lexer for C++ source: which lines hold code, as opposed to only
comments or whitespace, and where a block ends.

It is not a parser: it knows comments, numbers, string and character literals
(including raw strings) and nothing else, which is all it takes to tell a
comment or a string from code.
"""

from __future__ import annotations

import re
from collections.abc import Iterator

_RAW_STRING_START = re.compile(r'(?:u8|u|U|L)?R"([^()\\\s]{0,16})\(')
_NUMBER = re.compile(r"\d(?:'?[\w.])*")  # with digit separators: 1'000


def _tokens(text: str) -> Iterator[tuple[int, int, str]]:
    """Yield the line, the index and the first character of each piece of
    code: a literal, a number or a single character. A raw string yields one
    piece for each of its lines."""
    line = 1
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        in_word = i > 0 and (text[i - 1].isalnum() or text[i - 1] == "_")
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
        elif not in_word and (raw := _RAW_STRING_START.match(text, i)):
            end = text.find(")" + raw.group(1) + '"', raw.end())
            end = n if end < 0 else end + len(raw.group(1)) + 2
            last = line + text.count("\n", i, end)
            for number in range(line, last + 1):
                yield number, i, '"'
            line = last
            i = end
        else:
            yield line, i, c
            if c in "\"'":
                i = _skip_quoted(text, i, c)
            elif not in_word and (number := _NUMBER.match(text, i)):
                i = number.end()
            else:
                i += 1


def code_lines(text: str) -> set[int]:
    """Return the 1-based numbers of the lines that hold any code.

    A line holds code when some character on it that is not whitespace lies
    outside a comment. A line inside a multi-line string literal counts as
    code.
    """
    return {line for line, _, _ in _tokens(text)}


def block_end(text: str, line: int, column: int) -> int | None:
    """Return the line that closes the first `{` block after a position
    (1-based), not counting braces inside parentheses or brackets, such as
    those in a lambda's captures. None when there is no such block."""
    start = sum(len(t) for t in text.splitlines(keepends=True)[: line - 1]) + max(column, 1) - 1
    closes = {"(": ")", "[": "]", "{": "}"}
    expected: list[str] = []
    in_block = False
    for number, index, c in _tokens(text):
        if index < start:
            continue
        if c in closes:
            in_block = in_block or (c == "{" and not expected)
            expected.append(closes[c])
        elif expected and c == expected[-1]:
            expected.pop()
            if in_block and not expected:
                return number
    return None


def _skip_quoted(text: str, start: int, quote: str) -> int:
    """Return the index just past the literal that opens at `start`.

    An unterminated literal ends at the end of its line.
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
