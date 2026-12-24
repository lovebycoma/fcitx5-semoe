#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 fcitx5-semoe contributors
# SPDX-License-Identifier: MIT
"""Convert a Nalgaeset (날개셋) Semoe layout XML into the semoe.layout format.

The output is a line-based, tab-separated text file that the C++ engine loads
without any Nalgaeset knowledge. See docs/DATA_FORMAT.md for the format.

Usage:
    python3 -I tools/nalgaeset2semoe.py INPUT.xml -o data/semoe.layout
    python3 -I tools/nalgaeset2semoe.py INPUT.xml --check data/semoe.layout
"""

from __future__ import annotations

import argparse
import os
import re
import sys
import unicodedata
import xml.etree.ElementTree as ET
from dataclasses import dataclass

FORMAT_VERSION = 1

# Stages of the symbol extension ("T" in Nalgaeset expressions).
STAGES = (0, 100, 101, 102, 103)

VIRTUAL_UNIT_BASE = 500

# Keys that may stand in for another key inside a chord (docs/DATA_FORMAT.md).
# Not part of upstream Semoe: "/" as a second vowel shift lets the little
# finger take it when the ring finger is busy on "o" (ㅂ) or "l" (ㅈ).
CHORD_ALIASES = (("/", "."),)

# ---------------------------------------------------------------------------
# Nalgaeset unit names
# ---------------------------------------------------------------------------

# Nalgaeset names consonants by Latin letters of their components.
_CONSONANT_LETTERS = {
    "KIYEOK": "G",
    "NIEUN": "N",
    "TIKEUT": "D",
    "RIEUL": "R",
    "MIEUM": "M",
    "PIEUP": "B",
    "SIOS": "S",
    "IEUNG": "Q",
    "CIEUC": "J",
    "CHIEUCH": "C",
    "KHIEUKH": "K",
    "THIEUTH": "T",
    "PHIEUPH": "P",
    "HIEUH": "H",
    "PANSIOS": "Z",
    "YESIEUNG": "V",
    "YEORINHIEUH": "X",
}

# Medial names that do not follow the Unicode character name.
_MEDIAL_OVERRIDES = {
    "EUI": 0x1174,  # ㅢ (Unicode: YI)
    "F": 0x119E,  # ㆍ araea
    "FF": 0x11A2,  # ᆢ ssangaraea
    "FI": 0x11A1,  # ᆡ araea-i
    "OI": 0x116C,  # ㅚ (Unicode: OE)
    "OE": 0x1180,  # ᆀ (Unicode: O-E)
    "UEO": 0x116F,  # ㅝ (Unicode: WEO)
}

_JAMO_RANGES = ((0x1100, 0x1200), (0xA960, 0xA980), (0xD7B0, 0xD800))

SLOTS = ("cho", "jung", "jong")
_SLOT_OF_UNICODE = {"CHOSEONG": "cho", "JUNGSEONG": "jung", "JONGSEONG": "jong"}
_SLOT_OF_NALGAESET = {"CHO": "cho", "JUNG": "jung", "JONG": "jong"}


def _consonant_part(part: str) -> str:
    if part.startswith("SSANG"):
        return _consonant_part(part[5:]) * 2
    if part.startswith("KAPYEOUN"):
        return _consonant_part(part[8:]) + "Q"
    if part.startswith("CHITUEUM"):
        return "w" + _consonant_part(part[8:])
    if part.startswith("CEONGCHIEUM"):
        return _consonant_part(part[11:]) + "w"
    return _CONSONANT_LETTERS[part]


def build_unit_table() -> dict[tuple[str, str], int]:
    """Map (slot, Nalgaeset name without '_' padding) to a Unicode code point."""
    table: dict[tuple[str, str], int] = {}
    for start, end in _JAMO_RANGES:
        for cp in range(start, end):
            name = unicodedata.name(chr(cp), "")
            m = re.fullmatch(r"HANGUL (CHOSEONG|JUNGSEONG|JONGSEONG) (.+)", name)
            if not m or "FILLER" in name:
                continue
            slot = _SLOT_OF_UNICODE[m.group(1)]
            rest = m.group(2)
            if slot == "jung":
                key = rest.replace("-", "")
            else:
                try:
                    key = "".join(_consonant_part(p) for p in rest.split("-"))
                except KeyError:
                    continue  # letters Semoe never uses
            # Unicode names are unique per slot except for the overridden ones.
            table.setdefault((slot, key), cp)
    for key, cp in _MEDIAL_OVERRIDES.items():
        table[("jung", key)] = cp
    return table


UNIT_TABLE = build_unit_table()


@dataclass(frozen=True)
class Unit:
    slot: str  # cho / jung / jong
    code: int  # Unicode code point, or VIRTUAL_UNIT_BASE+n for virtual units

    def token(self) -> str:
        if self.code < 0x1000:
            return f"V{self.code}"
        return f"U+{self.code:04X}"


def resolve_unit(slot: str, name: str, virtual: dict[str, Unit]) -> Unit:
    if name.isdigit():
        return virtual[name]
    bare = name.strip("_")
    try:
        return Unit(slot, UNIT_TABLE[(slot, bare)])
    except KeyError:
        raise ValueError(f"unknown {slot} unit name {name!r}") from None


def resolve_key_unit(name: str) -> Unit:
    """Resolve a unit referenced from a key value (H3|name)."""
    if name.startswith("_"):
        return resolve_unit("jong", name, {})
    if name.endswith("_") and len(name) == 2 and ("jung", name[0]) not in UNIT_TABLE:
        return resolve_unit("cho", name, {})
    if ("jung", name.strip("_")) in UNIT_TABLE:
        return resolve_unit("jung", name, {})
    return resolve_unit("cho", name, {})


# ---------------------------------------------------------------------------
# Nalgaeset expression evaluator (the subset used by key values)
# ---------------------------------------------------------------------------


@dataclass(frozen=True)
class UnitRef:
    value: int | str  # 0xNNN0000 encoded virtual unit, or a unit name


@dataclass(frozen=True)
class Control:
    value: int


_TOKEN_RE = re.compile(
    r"\s*(?:"
    r"(?P<unit>H3\|(?:0x[0-9A-Fa-f]+|\w+))"
    r"|(?P<ctrl>C1\|(?:0x[0-9A-Fa-f]+|\d+))"
    r"|(?P<num>0x[0-9A-Fa-f]+|\d+)"
    r"|(?P<id>[A-Za-z_]\w*)"
    r"|(?P<op>==|!=|<=|>=|&&|\|\||[?:()<>!&|,=])"
    r")"
)


def _tokenize(text: str) -> list[tuple[str, object]]:
    tokens: list[tuple[str, object]] = []
    pos = 0
    text = text.strip()
    while pos < len(text):
        m = _TOKEN_RE.match(text, pos)
        if not m or m.end() == pos:
            raise SyntaxError(f"cannot tokenize {text!r} at {pos}")
        pos = m.end()
        kind = m.lastgroup
        raw = m.group(kind)
        if kind == "unit":
            arg = raw[3:]
            tokens.append(("val", UnitRef(int(arg, 0) if arg[0].isdigit() else arg)))
        elif kind == "ctrl":
            tokens.append(("val", Control(int(raw[3:], 0))))
        elif kind == "num":
            tokens.append(("val", int(raw, 0)))
        else:
            tokens.append((kind, raw))
    tokens.append(("end", None))
    return tokens


class Evaluator:
    """Recursive-descent evaluator. Both ternary branches are parsed, but only
    the chosen one is evaluated for side effects (assignments)."""

    def __init__(self, text: str, env: dict[str, int]):
        self.tokens = _tokenize(text)
        self.pos = 0
        self.env = env
        self.assigned: dict[str, int] = {}

    def run(self):
        value = self.comma(True)
        if self.tokens[self.pos][0] != "end":
            raise SyntaxError(f"trailing tokens in expression: {self.tokens[self.pos:]}")
        return value

    def peek(self):
        return self.tokens[self.pos]

    def take(self, op=None):
        tok = self.tokens[self.pos]
        if op is not None and tok != ("op", op):
            raise SyntaxError(f"expected {op!r}, got {tok!r}")
        self.pos += 1
        return tok

    def comma(self, live):
        value = self.assign(live)
        while self.peek() == ("op", ","):
            self.take()
            value = self.assign(live)
        return value

    def assign(self, live):
        tok = self.peek()
        nxt = self.tokens[self.pos + 1]
        if tok[0] == "id" and nxt == ("op", "="):
            self.pos += 2
            value = self.assign(live)
            if live:
                self.env[tok[1]] = value
                self.assigned[tok[1]] = value
            return value
        return self.ternary(live)

    def ternary(self, live):
        cond = self.binary(0, live)
        if self.peek() != ("op", "?"):
            return cond
        self.take()
        truth = bool(cond) if live else False
        a = self.comma(live and truth)
        self.take(":")
        b = self.assign_or_ternary(live and not truth)
        return a if truth else b

    def assign_or_ternary(self, live):
        return self.assign(live)

    _PRECEDENCE = (
        ("||",),
        ("&&",),
        ("|",),
        ("&",),
        ("==", "!="),
        ("<", "<=", ">", ">="),
    )

    def binary(self, level, live):
        if level == len(self._PRECEDENCE):
            return self.unary(live)
        left = self.binary(level + 1, live)
        while self.peek()[0] == "op" and self.peek()[1] in self._PRECEDENCE[level]:
            op = self.take()[1]
            right = self.binary(level + 1, live)
            left = self._apply(op, left, right)
        return left

    @staticmethod
    def _apply(op, a, b):
        if op == "||":
            return int(bool(a) or bool(b))
        if op == "&&":
            return int(bool(a) and bool(b))
        if not isinstance(a, int) or not isinstance(b, int):
            raise TypeError(f"operator {op} on non-integers {a!r}, {b!r}")
        return {
            "|": lambda: a | b,
            "&": lambda: a & b,
            "==": lambda: int(a == b),
            "!=": lambda: int(a != b),
            "<": lambda: int(a < b),
            "<=": lambda: int(a <= b),
            ">": lambda: int(a > b),
            ">=": lambda: int(a >= b),
        }[op]()

    def unary(self, live):
        if self.peek() == ("op", "!"):
            self.take()
            return int(not self.unary(live))
        return self.primary(live)

    def primary(self, live):
        kind, value = self.take()
        if kind == "val":
            return value
        if kind == "id":
            return self.env.get(value, 0)
        if (kind, value) == ("op", "("):
            inner = self.comma(live)
            self.take(")")
            return inner
        raise SyntaxError(f"unexpected token {value!r}")


def evaluate(text: str, env: dict[str, int]):
    ev = Evaluator(text, dict(env))
    return ev.run(), ev.assigned


# ---------------------------------------------------------------------------
# XML loading
# ---------------------------------------------------------------------------

# Nalgaeset writes control characters such as &#x01; that XML 1.0 forbids.
_BAD_CHAR_REF = re.compile(r"&#x0*(?:[0-8bBcCeEfF]|1[0-9a-fA-F]);")


def load_xml(path: str) -> ET.Element:
    with open(path, encoding="utf-8-sig") as f:
        text = f.read()
    return ET.fromstring(_BAD_CHAR_REF.sub("", text))


def _esc(text: str) -> str:
    return text.replace("\\", "\\\\").replace("\t", "\\t").replace("\n", "\\n")


def _hex_string(text: str) -> str:
    return " ".join(f"U+{ord(c):04X}" for c in text)


@dataclass
class Layout:
    name: str
    virtual: dict[str, Unit]
    keys: list[tuple[str, int, int, int, str, str, int | None]]
    combos: list[tuple[str, Unit, Unit, Unit]]
    abbrevs: list[tuple[str, str]]
    symbol_states: list[tuple[int, int, int, str]]
    symbol_results: list[tuple[int, int, str]]
    candidates: list[tuple[str, list[str]]]
    chord_aliases: list[tuple[str, str]]


def convert(root: ET.Element) -> Layout:
    scheme = root.find("InputSchemeSetting")
    name = scheme.get("name") if scheme is not None else "Semoe"

    virtual: dict[str, Unit] = {}
    for vu in root.iter("VirtualUnit"):
        slot = _SLOT_OF_NALGAESET[vu.get("unit")]
        target = resolve_unit(slot, vu.get("to"), {})
        virtual[vu.get("from")] = Unit(slot, int(vu.get("from")))
        if target.code != 0x1169:
            raise ValueError("only a virtual ㅗ is supported")

    keys = []
    for key in root.iter("Key"):
        ch = chr(int(key.get("at"), 0))
        expr = key.get("value")
        for stage in STAGES:
            for caps in (0, 1):
                for scroll in (0, 1):
                    env = {"T": stage, "P": caps, "N": 2 if scroll else 0}
                    value, assigned = evaluate(expr, env)
                    next_stage = assigned.get("T")
                    action, arg = _key_action(value, virtual)
                    keys.append((ch, stage, caps, scroll, action, arg, next_stage))

    combos = []
    for mix in root.iter("UnitMix"):
        slot = _SLOT_OF_NALGAESET[mix.get("unit")]
        a, b, to = (resolve_unit(slot, mix.get(x), virtual) for x in ("a", "b", "to"))
        combos.append((slot, a, b, to))

    abbrevs = [(h.get("from"), h.get("to")) for h in root.iter("HanSubst")]

    symbol_states = []
    symbol_results = []
    for uc in root.iter("UserCompo"):
        state = int(uc.get("state"))
        key = int(uc.get("key"), 0)
        if uc.get("newstate") is not None:
            symbol_states.append((state, key, int(uc.get("newstate")), uc.get("interim")))
        else:
            symbol_results.append((state, key, uc.get("result")))

    candidates = []
    convert_helper = root.find(".//ConvertHelper/UserCandiTable")
    if convert_helper is not None:
        for uc in convert_helper.iter("UserCandi"):
            candidates.append((uc.get("key"), [c.get("data") for c in uc.iter("Candidate")]))

    normal = {k[0]: k[4] for k in keys if k[1:4] == (0, 0, 0)}
    for alias, target in CHORD_ALIASES:
        if normal.get(alias) != "char" or normal.get(target) not in SLOTS:
            raise ValueError(f"chord alias {alias!r} -> {target!r} no longer fits the layout")

    return Layout(
        name,
        virtual,
        keys,
        combos,
        abbrevs,
        symbol_states,
        symbol_results,
        candidates,
        list(CHORD_ALIASES),
    )


def _key_action(value, virtual: dict[str, Unit]) -> tuple[str, str]:
    if isinstance(value, Control):
        return "stage", str(value.value)
    if isinstance(value, UnitRef):
        if isinstance(value.value, int):
            code = value.value >> 16
            unit = virtual[str(code)]
        else:
            unit = resolve_key_unit(value.value)
        return unit.slot, unit.token()
    if isinstance(value, int):
        if value == 0:
            return "none", "-"
        return "char", f"U+{value:04X}"
    raise TypeError(f"unexpected key value {value!r}")


# ---------------------------------------------------------------------------
# Output
# ---------------------------------------------------------------------------


def render(layout: Layout, source: str) -> str:
    out: list[str] = []
    w = out.append
    w("# Semoe keyboard layout data for fcitx5-semoe.")
    w("# Generated by tools/nalgaeset2semoe.py. Do not edit by hand.")
    w("# Derived from the Semoe keyboard by Sinseiki (ssgi.kr), CC BY-SA 4.0.")
    w(f"# Source: {source}")
    w("# Format: docs/DATA_FORMAT.md")
    w(f"format\t{FORMAT_VERSION}")
    w(f"name\t{_esc(layout.name)}")

    w("")
    w("[virtual]")
    w("# id\tslot\tdisplay")
    for vid, unit in sorted(layout.virtual.items()):
        w(f"V{vid}\t{unit.slot}\tU+1169")

    w("")
    w("[keys]")
    w("# key\tstage\tcaps\tscroll\taction\targ\tnext_stage")
    for ch, stage, caps, scroll, action, arg, nxt in layout.keys:
        nxt_s = "-" if nxt is None else str(nxt)
        w(f"U+{ord(ch):04X}\t{stage}\t{caps}\t{scroll}\t{action}\t{arg}\t{nxt_s}")

    w("")
    w("[chord-alias]")
    w("# key\ttarget")
    for alias, target in layout.chord_aliases:
        w(f"U+{ord(alias):04X}\tU+{ord(target):04X}")

    w("")
    w("[combine]")
    w("# slot\ta\tb\tresult")
    for slot, a, b, to in layout.combos:
        w(f"{slot}\t{a.token()}\t{b.token()}\t{to.token()}")

    w("")
    w("[abbrev]")
    w("# syllable (code points)\texpansion")
    for src, dst in layout.abbrevs:
        w(f"{_hex_string(src)}\t{_esc(dst)}")

    w("")
    w("[symbol-state]")
    w("# state\tinput\tnext_state\tinterim")
    for state, key, nxt, interim in layout.symbol_states:
        w(f"{state}\tU+{key:04X}\t{nxt}\t{_esc(interim)}")

    w("")
    w("[symbol-result]")
    w("# state\tinput\tresult")
    for state, key, result in layout.symbol_results:
        w(f"{state}\tU+{key:04X}\t{_esc(result)}")

    w("")
    w("[candidates]")
    w("# key\tcandidate...")
    for key, cands in layout.candidates:
        w("\t".join([_esc(key)] + [_esc(c) for c in cands]))
    w("")
    return "\n".join(out)


def read_upstream(xml_path: str) -> str:
    """Return the "<url> <commit>" line of the UPSTREAM file beside xml_path."""
    upstream = os.path.join(os.path.dirname(os.path.abspath(xml_path)), "UPSTREAM")
    with open(upstream, encoding="utf-8") as f:
        return f.readline().strip()


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("xml", help="Nalgaeset layout XML")
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("-o", "--output", help="write the layout file here")
    group.add_argument("--check", metavar="FILE", help="fail if FILE is not up to date")
    parser.add_argument(
        "--source",
        help="source description written into the header "
        "(default: contents of UPSTREAM next to the input file)",
    )
    args = parser.parse_args(argv)
    if args.source is None:
        args.source = read_upstream(args.xml)

    text = render(convert(load_xml(args.xml)), args.source)
    if args.check:
        with open(args.check, encoding="utf-8") as f:
            if f.read() != text:
                print(f"{args.check} is out of date; regenerate it", file=sys.stderr)
                return 1
        return 0
    with open(args.output, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
