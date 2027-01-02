import unittest
from pathlib import Path

from digital_panel.controls import Gesture
from digital_panel.model import Panel, load_plan

PLAN = load_plan(Path(__file__).resolve().parents[1] / "digital_panel/example.json")


class ControlsTest(unittest.TestCase):
    def setUp(self):
        self.panel = Panel(PLAN, lambda: 0)
        for name, value in [("S2", "HALT"), ("W2", "STRAIGHT"), ("R9", "NEUTRAL")]:
            self.panel.update(1, name, value, synced=True)
        self.g = Gesture(self.panel, True)
        self.pair = {7: "G1", 42: "S2"}

    def test_overlap_once_and_rearm(self):
        self.g.update({7: "G1"}, 0)
        self.g.update(self.pair, 900)
        self.assertIsNone(self.g.update(self.pair, 1049))
        self.assertEqual(self.g.update(self.pair, 1050).object_id, 1)
        self.assertIsNone(self.g.update(self.pair, 5000))
        self.g.update({42: "S2"}, 5010)
        self.assertIsNone(self.g.update(self.pair, 6000))
        self.g.update({}, 6010)
        self.g.update({42: "S2"}, 6011)
        self.g.update(self.pair, 6020)
        self.assertEqual(self.g.update(self.pair, 6170).action, "ROUTE")

    def test_cancel_until_all_released(self):
        for invalid in [{7: "G1"}, {7: "G1", 42: "G1"}, {7: "G1", 42: "W2"},
                        {7: "", 42: "S2"}, {7: "G1", 43: "S2"},
                        {7: "G1", 42: "S2", 66: "W2"}]:
            with self.subTest(invalid=invalid):
                self.g.update(self.pair, 0)
                self.assertIsNone(self.g.update(invalid, 149))
                self.assertIsNone(self.g.update(self.pair, 150))
                self.assertIsNone(self.g.update(self.pair, 5000))
                self.g.update({}, 5010)

    def test_groups(self):
        for group, key in [("WGT", "W2"), ("WSpT", "W2"), ("WESpT", "W2"),
                           ("HaGT", "S2"), ("FRT", "S2"), ("RWT", "R9")]:
            pair = {1: "@" + group, 2: key}
            self.g.update(pair, 0)
            self.assertEqual(self.g.update(pair, 150).action, group)
            self.assertIsNone(self.g.update(pair, 300))
            self.g.update({}, 350)
        self.assertEqual(self.panel.state("W2").actual, "STRAIGHT")

    def test_invalid_or_offline(self):
        for keys in [("W2", "@HaGT"), ("G1", "W2"), ("@WGT", "@HaGT"),
                     ("S2", "S2"), ("S1", "G3")]:
            pair = dict(enumerate(keys))
            self.g.update(pair, 0)
            self.assertIsNone(self.g.update(pair, 150))
            self.g.update({}, 151)
        disabled = Gesture(self.panel, False)
        disabled.update(self.pair, 0)
        self.assertIsNone(disabled.update(self.pair, 150))
        self.g.update(self.pair, 0)
        self.panel.disconnect(1)
        self.assertIsNone(self.g.update(self.pair, 150))

    def test_short_overlap_feedback_survives_release(self):
        for remaining in ({7: "G1"}, {}):
            self.g.update(self.pair, 1000)
            self.assertIsNone(self.g.update(remaining, 1084))
            self.g.update({}, 1500)
            self.assertEqual(self.g.message, "Zu kurz · 84 von 150 ms")

    def test_pending_reason(self):
        self.panel.request("W2", "DIVERGING")
        self.g.update({1: "@WGT", 2: "W2"}, 0)
        self.g.update({}, 500)
        self.assertEqual(self.g.message, "W2 gesperrt · Auftrag offen")
