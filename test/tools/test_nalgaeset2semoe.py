# SPDX-FileCopyrightText: 2026 fcitx5-hangul-semoe contributors
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Tests for tools/nalgaeset2semoe.py. Run: python3 -I THIS_FILE REPO_ROOT"""

import importlib.util
import pathlib
import sys
import unittest

ROOT = pathlib.Path(sys.argv.pop(1) if len(sys.argv) > 1 else ".").resolve()
_spec = importlib.util.spec_from_file_location("conv", ROOT / "tools" / "nalgaeset2semoe.py")
conv = importlib.util.module_from_spec(_spec)
sys.modules["conv"] = conv
_spec.loader.exec_module(conv)


class UnitNames(unittest.TestCase):
    def test_simple_consonants(self):
        self.assertEqual(conv.resolve_unit("cho", "G_", {}).code, 0x1100)
        self.assertEqual(conv.resolve_unit("jong", "G_", {}).code, 0x11A8)
        self.assertEqual(conv.resolve_unit("cho", "Q_", {}).code, 0x110B)

    def test_compound_consonants(self):
        self.assertEqual(conv.resolve_unit("cho", "GG", {}).code, 0x1101)
        self.assertEqual(conv.resolve_unit("cho", "BT", {}).code, 0x1129)  # ᄩ
        self.assertEqual(conv.resolve_unit("jong", "RX", {}).code, 0x11D9)  # ᇙ
        self.assertEqual(conv.resolve_unit("jong", "VS", {}).code, 0x11F1)  # ᇱ
        self.assertEqual(conv.resolve_unit("cho", "wS", {}).code, 0x113C)  # chitueum ᄼ
        self.assertEqual(conv.resolve_unit("cho", "Sw", {}).code, 0x113E)  # ceongchieum ᄾ

    def test_medials(self):
        for name, cp in {"A_": 0x1161, "EO": 0x1165, "YEO": 0x1167, "EUI": 0x1174,
                         "OI": 0x116C, "OE": 0x1180, "UEO": 0x116F, "WA": 0x116A,
                         "F_": 0x119E, "FF": 0x11A2}.items():
            self.assertEqual(conv.resolve_unit("jung", name, {}).code, cp, name)

    def test_key_units(self):
        self.assertEqual(conv.resolve_key_unit("_Q"), conv.Unit("jong", 0x11BC))
        self.assertEqual(conv.resolve_key_unit("Q_"), conv.Unit("cho", 0x110B))
        self.assertEqual(conv.resolve_key_unit("H_"), conv.Unit("cho", 0x1112))
        self.assertEqual(conv.resolve_key_unit("A_"), conv.Unit("jung", 0x1161))
        self.assertEqual(conv.resolve_key_unit("BS"), conv.Unit("cho", 0x1121))
        self.assertEqual(conv.resolve_key_unit("YOI"), conv.Unit("jung", 0x1188))  # ᆈ


class Expressions(unittest.TestCase):
    def ev(self, text, **env):
        return conv.evaluate(text, env)

    def test_nested_ternary(self):
        expr = "T==101 ? 0x5B : P ? N&2 ? 0x3003 : 0x22 : 0x27"
        self.assertEqual(self.ev(expr, T=0, P=0, N=0)[0], 0x27)
        self.assertEqual(self.ev(expr, T=0, P=1, N=0)[0], 0x22)
        self.assertEqual(self.ev(expr, T=0, P=1, N=2)[0], 0x3003)
        self.assertEqual(self.ev(expr, T=101, P=1, N=2)[0], 0x5B)

    def test_units_and_controls(self):
        self.assertEqual(self.ev("H3|_Q")[0], conv.UnitRef("_Q"))
        self.assertEqual(self.ev("H3|0x1F40000")[0], conv.UnitRef(0x1F40000))
        self.assertEqual(self.ev("T==100&&!E&&!F ? C1|101 : 0x2030", T=100)[0], conv.Control(101))

    def test_assignment_only_in_taken_branch(self):
        value, assigned = self.ev("T==101 ? (T=0x65, 0x25CB) : 0x64", T=101)
        self.assertEqual((value, assigned), (0x25CB, {"T": 0x65}))
        value, assigned = self.ev("T==101 ? (T=0x65, 0x25CB) : 0x64", T=0)
        self.assertEqual((value, assigned), (0x64, {}))


class Conversion(unittest.TestCase):
    def test_sequential_xml_has_identical_data(self):
        seq = conv.convert(conv.load_xml(ROOT / "third_party/semo-e/semoe-sequential.xml"))
        self.assertEqual(conv.render(seq, ""), conv.render(self.layout, ""))

    @classmethod
    def setUpClass(cls):
        cls.layout = conv.convert(conv.load_xml(ROOT / "third_party/semo-e/semoe-chord.xml"))

    def test_counts(self):
        self.assertEqual(len(self.layout.combos), 439)
        self.assertEqual(len(self.layout.abbrevs), 1363)

    def test_spec_modern_rules_present(self):
        combos = {(s, a.code, b.code): t.code for s, a, b, t in self.layout.combos}

        def combines(slot, a, b, result):
            got = combos.get((slot, a, b)) or combos.get((slot, b, a))
            self.assertEqual(got, result, f"{slot} {chr(a)}+{chr(b)}")

        # Spec appendix "현대 한글의 낱자 결합 방식 안내".
        for a, b, r in [(0x1100, 0x110B, 0x1101), (0x1103, 0x110B, 0x1104),
                        (0x1107, 0x110B, 0x1108), (0x1109, 0x110B, 0x110A),
                        (0x110C, 0x110B, 0x110D), (0x110C, 0x1112, 0x110E),
                        (0x1100, 0x1112, 0x110F), (0x1103, 0x1112, 0x1110),
                        (0x1107, 0x1112, 0x1111)]:
            combines("cho", a, b, r)
        for a, b, r in [(0x1161, 0x1175, 0x1162), (0x1173, 0x1175, 0x1174),
                        (0x1165, 0x1161, 0x116D), (0x1166, 0x1175, 0x1171),
                        (0x1173, 0x1161, 0x119E), (0x1173, 0x1165, 0x11A2)]:
            combines("jung", a, b, r)
        for a, b, r in [(0x11A8, 0x11BC, 0x11A9), (0x11BA, 0x11BC, 0x11BB),
                        (0x11A8, 0x11BA, 0x11AA), (0x11AB, 0x11AF, 0x11AC),
                        (0x11AB, 0x11BC, 0x11AD), (0x11AF, 0x11A8, 0x11B0),
                        (0x11B7, 0x11A8, 0x11B0), (0x11AF, 0x11B7, 0x11B1),
                        (0x11AF, 0x11B8, 0x11B2), (0x11AF, 0x11BA, 0x11B3),
                        (0x11BC, 0x11B7, 0x11B4), (0x11BC, 0x11B8, 0x11B5),
                        (0x11B8, 0x11BA, 0x11B9), (0x11AB, 0x11B7, 0x11C0),
                        (0x11AF, 0x11BC, 0x11A8)]:
            combines("jong", a, b, r)

    def test_vowel_shift_ya_exception(self):
        combos = {(a.token(), b.token()): t.token() for _, a, b, t in self.layout.combos}
        self.assertEqual(combos.get(("V500", "U+1173")), "U+1163")  # . + g = ㅑ
        # v + g must not give ㅑ (it yields Old Hangul ퟼ instead).
        self.assertNotEqual(combos.get(("U+1169", "U+1173")), "U+1163")

    def test_generated_file_is_up_to_date(self):
        source = conv.read_upstream(ROOT / "third_party/semo-e/semoe-chord.xml")
        text = conv.render(self.layout, source)
        self.assertEqual((ROOT / "data/semoe.layout").read_text(encoding="utf-8"), text,
                         "regenerate data/semoe.layout")


if __name__ == "__main__":
    unittest.main()
