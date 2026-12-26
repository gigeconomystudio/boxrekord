"""Tests for the controller test tool. They need no controller and no rekordbox: python3 -m unittest discover tests"""
import importlib.machinery, importlib.util, io, json, os, subprocess, sys, tempfile, unittest
from contextlib import redirect_stdout

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")


def load(path):
    loader = importlib.machinery.SourceFileLoader(os.path.basename(path).replace("-", "_"), os.path.join(ROOT, path))
    mod = importlib.util.module_from_spec(importlib.util.spec_from_loader(loader.name, loader))
    sys.dont_write_bytecode = True
    loader.exec_module(mod)
    return mod


deck, reports = load("bin/rekordbox-decktest"), load("tools/device-reports")

# A made-up controller in rekordbox's file format.
MAPPING = """@file,1,TEST-1
#name,function,type,input,deck1,deck2,deck3,deck4,output,deck1,deck2,deck3,deck4,option,comment
PlayPause,PlayPause,Button,900B,0,1,,,900B,0,1,,,Fast,Play
PlayPause,PlayPause+Shift,Button,900E,0,1,,,900E,0,1,,,Fast,Play
#ChannelFader,ChannelFader,KnobSliderHiRes,B013,0,1,2,3,,,,,,,Hidden rows still count
#CrossFader,CrossFader,KnobSliderHiRes,B61F,,,,,,,,,,Fast,
Load,Load,Button,,9646,9647,,,,,,,,,Complete codes per deck
PAD1_HotCue,PAD1_PadMode1,Pad,9000,7,9,,,9000,7,9,,,Fast,
ChannelLevel,ChannelLevel,Indicator,,,,,,B002,0,1,,,RO,Only sent to the deck
#,,Button,9410,,,,,,,,,,,No function
""".splitlines()

RECORDING = """Waiting for data. Press Ctrl+C to end.
Source  Event                  Ch  Data
 24:0   Note on                 0, note 11, velocity 127
 24:0   Note off                0, note 11
 24:0   Control change          0, controller 19, value 0
 24:0   Control change          0, controller 51, value 0
 24:0   Control change          0, controller 19, value 127
 24:0   Control change          6, controller 31, value 60
 24:0   Control change          6, controller 31, value 62
 24:0   Note on                 0, note 14, velocity 127
 24:0   Note on                 9, note 0, velocity 127
 24:0   Note on                 5, note 99, velocity 127
"""


class Mapping(unittest.TestCase):
    def setUp(self):
        self.m = deck.parse_mapping(MAPPING)

    def test_codes(self):
        self.assertEqual(self.m[0x91, 0x0B]["deck"], 2)
        self.assertEqual(self.m[0x96, 0x47]["name"], "Load")
        self.assertEqual(self.m[0x99, 0x00]["name"], "PAD1_PadMode1")
        self.assertEqual(self.m[0xB6, 0x1F]["deck"], 0)
        self.assertNotIn((0xB0, 0x02), self.m)
        self.assertNotIn((0x94, 0x10), self.m)

    def test_core(self):
        core = {deck.label(i) for i in self.m.values() if i["needed"]}
        self.assertEqual(core, {"PlayPause (deck 1)", "PlayPause (deck 2)", "ChannelFader (deck 1)", "ChannelFader (deck 2)",
                                "CrossFader", "Load (deck 1)", "Load (deck 2)", "PAD1_PadMode1 (deck 1)", "PAD1_PadMode1 (deck 2)"})

    def test_names(self):
        self.assertEqual(deck.plain("PIONEER DDJ-SB"), deck.plain("DDJ-SB"))
        self.assertNotEqual(deck.plain("DDJ-SB"), deck.plain("DDJ-SB2"))


class Connect(unittest.TestCase):
    def test_own_listener_does_not_count(self):
        out = "TEST-1\n\nOutput 0\n  Tx bytes     : 675\n"
        own = "  Owner PID    : 123\n  Mode         : native\n"
        inp = "Input 0\n  Rx bytes     : 9\n"
        self.assertEqual(deck.midi_out(out + inp + own), (675, False))
        self.assertEqual(deck.midi_out(out + own + inp), (675, True))
        self.assertEqual(deck.midi_out(""), (0, False))


class Controls(unittest.TestCase):
    def test_replay(self):
        with tempfile.NamedTemporaryFile("w", suffix=".txt") as f:
            f.write(RECORDING), f.flush()
            res = {}
            with redirect_stdout(io.StringIO()):
                deck.controls({"card": None}, res, deck.parse_mapping(MAPPING), 5, f.name)
        r = res["controls"]
        # The crossfader moved by only 2, so it must not count as working.
        self.assertEqual(r["found"], ["ChannelFader (deck 1)", "PAD1_PadMode1 (deck 2)", "PlayPause (deck 1)"])
        self.assertIn("CrossFader", r["missing"])
        self.assertEqual(r["other_controls"], ["PlayPause+Shift (deck 1)"])
        self.assertEqual(r["not_in_mapping"], ["9563"])
        self.assertFalse(r["ok"])


class Reports(unittest.TestCase):
    good = {"schema": 1, "name": "TEST-1", "usb_id": "2b73:0041", "firmware": "0100", "interfaces": ["01/01"],
            "tested": "2026-12-25", "arch": "x86_64", "kernel": "7.3.0", "rekordbox": "7.3.0", "proton": None,
            "boxrekord": None, "results": {"controls": {"ok": False, "found": ["a"], "missing": ["b"],
                                                        "other_controls": [], "not_in_mapping": []}}}

    def check(self, d, name="TEST-1.json"):
        with tempfile.TemporaryDirectory() as t:
            with open(os.path.join(t, name), "w") as f:
                json.dump(d, f)
            return reports.problems(os.path.join(t, name))[0]

    def test_good(self):
        self.assertEqual(self.check(self.good), [])
        self.assertEqual(reports.cell(self.good, "controls"), "1 of 2")

    def test_bad(self):
        self.assertTrue(self.check({**self.good, "serial": "ABC123"}))
        self.assertTrue(self.check({**self.good, "kernel": "/home/someone"}))
        self.assertTrue(self.check(self.good, "OTHER.json"))
        self.assertTrue(self.check({k: v for k, v in self.good.items() if k != "usb_id"}))

    def test_repo_is_up_to_date(self):
        p = subprocess.run([sys.executable, os.path.join(ROOT, "tools/device-reports"), "--check"], capture_output=True, text=True)
        self.assertEqual(p.returncode, 0, p.stderr)


if __name__ == "__main__":
    unittest.main()
