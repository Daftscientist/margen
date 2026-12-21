# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""Read the literal values in JavaScript source: strings, numbers, arrays, objects and named constants.

The engine has no JavaScript, so the web-platform-tests runner (scripts/verify/wpt.py) reads the data that tests pass to
their helper functions instead of running the tests. This module is the reader. It understands only literals: an
argument that is a variable, a call or an expression other than string concatenation and `|` of known constants is
reported as not literal, and the case it belongs to is left out (tests/wpt/README.md says how that is counted).
"""
import re


class NotLiteral(Exception):
    """The source at this point is not a literal this reader understands."""


_PUNCT = set("[]{}(),:;|+.=")
_IDENT = re.compile(r"[A-Za-z_$][\w$]*")
_NUMBER = re.compile(r"0[xX][0-9a-fA-F]+|(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?")


def _string(src, i):
    """Reads the string literal starting at src[i] (a quote or backtick); returns (value, index after it)."""
    quote = src[i]
    out = []
    i += 1
    while i < len(src):
        c = src[i]
        if c == quote:
            return "".join(out), i + 1
        if quote == "`" and c == "$" and src.startswith("${", i):
            # A template with a substitution is not a literal: skip to its end (substitutions may nest braces).
            depth, i = 0, i + 1
            while i < len(src):
                c = src[i]
                if c == "{":
                    depth += 1
                elif c == "}":
                    depth -= 1
                elif c == "`" and depth == 0:
                    return NotLiteral, i + 1
                i += 1
            raise NotLiteral("unterminated template")
        if c == "\\":
            i += 1
            e = src[i]
            simple = {"n": "\n", "t": "\t", "r": "\r", "b": "\b", "f": "\f", "v": "\v", "0": "\0"}
            if e in simple and not (e == "0" and i + 1 < len(src) and src[i + 1].isdigit()):
                out.append(simple[e])
                i += 1
            elif e == "x":
                out.append(chr(int(src[i + 1:i + 3], 16)))
                i += 3
            elif e == "u":
                if src[i + 1] == "{":
                    end = src.index("}", i)
                    out.append(chr(int(src[i + 2:end], 16)))
                    i = end + 1
                else:
                    unit = int(src[i + 1:i + 5], 16)
                    i += 5
                    # A surrogate pair written as two escapes is one character.
                    if 0xD800 <= unit < 0xDC00 and src.startswith("\\u", i):
                        low = int(src[i + 2:i + 6], 16)
                        if 0xDC00 <= low < 0xE000:
                            unit = 0x10000 + ((unit - 0xD800) << 10) + (low - 0xDC00)
                            i += 6
                    out.append(chr(unit))
            elif e == "\r" or e == "\n":
                i += 2 if src.startswith("\r\n", i) else 1  # line continuation
            else:
                out.append(e)
                i += 1
            continue
        if c == "\n" and quote != "`":
            raise NotLiteral("unterminated string")
        out.append(c)
        i += 1
    raise NotLiteral("unterminated string")


def tokenize(src, start=0):
    """Yields (kind, value, index) tokens from src[start:]; kinds: str, num, ident, punct."""
    i, n = start, len(src)
    while i < n:
        c = src[i]
        if c.isspace():
            i += 1
        elif src.startswith("//", i):
            j = src.find("\n", i)
            i = n if j < 0 else j + 1
        elif src.startswith("/*", i):
            j = src.find("*/", i + 2)
            i = n if j < 0 else j + 2
        elif c in "'\"`":
            value, j = _string(src, i)
            yield ("template" if value is NotLiteral else "str"), value, i
            i = j
        elif c.isdigit() or (c == "." and i + 1 < n and src[i + 1].isdigit()):
            m = _NUMBER.match(src, i)
            text = m.group(0)
            yield "num", int(text, 16) if text[:2].lower() == "0x" else float(text), i
            i = m.end()
        elif _IDENT.match(src, i):
            m = _IDENT.match(src, i)
            yield "ident", m.group(0), i
            i = m.end()
        elif c in _PUNCT:
            yield "punct", c, i
            i += 1
        else:
            yield "other", c, i
            i += 1


class Reader:
    """Reads literal values from a token stream. constants maps identifiers to their values."""

    def __init__(self, src, start=0, constants=None):
        # Tokens are read lazily: only as far as the value being read, so what follows it in the file does not matter.
        self._source = tokenize(src, start)
        self.tokens = []
        self.pos = 0
        self.constants = dict(constants or {})
        self.constants.update({"true": True, "false": False, "null": None, "undefined": None})

    def peek(self):
        while self.pos >= len(self.tokens):
            token = next(self._source, None)
            if token is None:
                return ("eof", None, -1)
            self.tokens.append(token)
        return self.tokens[self.pos]

    def take(self):
        token = self.peek()
        self.pos += 1
        return token

    def expect(self, value):
        kind, got, _ = self.take()
        if got != value or kind != "punct":
            raise NotLiteral("expected %r, got %r" % (value, got))

    def value(self):
        """A literal, with string concatenation (+) and bitwise or (|) of numbers folded."""
        result = self._primary()
        while self.peek()[0] == "punct" and self.peek()[1] in "+|":
            op = self.take()[1]
            right = self._primary()
            if op == "+" and isinstance(result, str) and isinstance(right, str):
                result += right
            elif op == "|" and isinstance(result, (int, float)) and isinstance(right, (int, float)):
                result = int(result) | int(right)
            else:
                raise NotLiteral("expression")
        return result

    def _primary(self):
        kind, value, _ = self.take()
        if kind in ("str", "num"):
            return value
        if kind == "ident":
            if value in self.constants:
                return self.constants[value]
            raise NotLiteral("identifier %s" % value)
        if kind == "punct" and value == "[":
            items = []
            while self.peek()[1] != "]":
                items.append(self.value())
                if self.peek()[1] == ",":
                    self.take()
                elif self.peek()[1] != "]":
                    raise NotLiteral("array")
            self.take()
            return items
        if kind == "punct" and value == "{":
            obj = {}
            while self.peek()[1] != "}":
                key_kind, key, _ = self.take()
                if key_kind not in ("str", "ident", "num"):
                    raise NotLiteral("object key")
                self.expect(":")
                obj[key] = self.value()
                if self.peek()[1] == ",":
                    self.take()
                elif self.peek()[1] != "}":
                    raise NotLiteral("object")
            self.take()
            return obj
        raise NotLiteral("unexpected %r" % (value,))

    def skip_argument(self):
        """Skips one argument of a call, whatever it is; stops before the ',' or ')' that ends it."""
        depth = 0
        while True:
            kind, value, _ = self.peek()
            if kind == "eof":
                return
            if kind == "punct" and value in "([{":
                depth += 1
            elif kind == "punct" and value in ")]}":
                if depth == 0:
                    return
                depth -= 1
            elif kind == "punct" and value == "," and depth == 0:
                return
            self.take()


def call_arguments(src, open_paren, constants=None):
    """The arguments of the call whose '(' is at src[open_paren]: a list with one entry per argument, each the literal
    value or NotLiteral (the class) where the argument is not a literal."""
    reader = Reader(src, open_paren, constants)
    reader.expect("(")
    args = []
    while reader.peek()[1] != ")":
        if reader.peek()[0] == "eof":
            raise NotLiteral("unterminated call")
        mark = reader.pos
        try:
            value = reader.value()
            if reader.peek()[1] not in (",", ")"):
                raise NotLiteral("expression")
            args.append(value)
        except NotLiteral:
            reader.pos = mark
            reader.skip_argument()
            args.append(NotLiteral)
        if reader.peek()[1] == ",":
            reader.take()
    return args


def assignment_value(src, name, constants=None):
    """The literal assigned by `var|let|const NAME = <literal>` in src."""
    m = re.search(r"\b(?:var|let|const)\s+%s\s*=" % re.escape(name), src)
    if not m:
        raise NotLiteral("no assignment to %s" % name)
    return Reader(src, m.end(), constants).value()


def self_test():
    assert call_arguments('f("a" + \'b\', [1, 2], x, {k: "v"})', 1) == ["ab", [1, 2], NotLiteral, {"k": "v"}]
    assert call_arguments('f(`t`, "\\u00e9\\n", "\\ud83d\\ude00")', 1) == ["t", "é\n", "\U0001F600"]
    assert call_arguments("f(`a${b}`, 'c')", 1) == [NotLiteral, "c"]
    assert assignment_value("var T = 1; var x = [{a: T | 4, b: 'q'}];", "x", {"T": 1}) == [{"a": 5, "b": "q"}]
    assert call_arguments('f("a" /* c */, // d\n "b")', 1) == ["a", "b"]
    print("jsliteral self-test: ok")


if __name__ == "__main__":
    self_test()
