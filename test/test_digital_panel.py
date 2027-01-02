import json
import tempfile
import unittest
from pathlib import Path

from digital_panel.model import Panel, State, load_plan

EXAMPLE = Path(__file__).resolve().parents[1] / "digital_panel/example.json"


class PanelTest(unittest.TestCase):
    def setUp(self):
        self.now = 0
        self.plan = load_plan(EXAMPLE)
        self.panel = Panel(self.plan, lambda: self.now)

    def test_example(self):
        kinds = [e.kind for e in self.plan.elements.values()]
        self.assertEqual(kinds.count("track"), 3)
        self.assertGreaterEqual(kinds.count("block"), 3)
        for name in self.plan.elements:
            self.assertEqual(self.panel.state(name), State())
        for address in (None, 1, 255):
            self.assertFalse(self.panel.update(address, "G1", "FREE", synced=True))
        self.assertEqual(self.panel.state("G1"), State())

    def test_validation(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "plan.json"
            for key, value in [("source", True), ("source", 255), ("id", 2),
                               ("kind", "other"), ("name", "W1"), ("next", []),
                               ("next", ["G1"]), ("next", ["missing"]),
                               ("next", ["W1", "W1"]), ("typo", 1)]:
                with self.subTest(key=key, value=value):
                    data = json.loads(EXAMPLE.read_text())
                    data["elements"][0][key] = value
                    path.write_text(json.dumps(data))
                    with self.assertRaises(ValueError):
                        load_plan(path)
            path.write_text('{"version":1,' + EXAMPLE.read_text()[1:])
            with self.assertRaises(ValueError):
                load_plan(path)
            data = json.loads(EXAMPLE.read_text())
            data["elements"].pop(0)
            data.pop("layout")
            data.pop("routes")
            path.write_text(json.dumps(data))
            self.assertNotIn("G1", load_plan(path).elements)

    def test_layout(self):
        self.assertEqual(self.plan.layout["W1"], (280, 114))
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "plan.json"
            for pos in ([1, 2], [120, 114], [False, 99], [200]):
                data = json.loads(EXAMPLE.read_text())
                data["layout"]["W1"] = pos
                path.write_text(json.dumps(data))
                with self.assertRaises(ValueError):
                    load_plan(path)

    def test_blocks(self):
        p = self.panel
        for name in ("B2", "B3"):
            self.assertTrue(p.update(3, name, "OCCUPIED", synced=True))
        self.assertFalse(p.update(4, "B2", "FREE", synced=True))
        self.assertEqual(p.state("B2").actual, "OCCUPIED")
        self.assertEqual(p.state("B3").actual, "OCCUPIED")
        self.assertFalse(p.update(3, "B2", "FREI"))
        self.assertEqual(p.state("B2"), State())
        p.update(3, "B3", "FREE")
        self.now = self.plan.freshness_ms
        self.assertEqual(p.state("B3"), State())

    def test_feedback_and_result_are_independent(self):
        p = self.panel
        p.update(1, "W1", "STRAIGHT", synced=True)
        number = p.request("W1", "DIVERGING")
        self.assertEqual(p.state("W1"), State("STRAIGHT", "DIVERGING", number))
        with self.assertRaises(ValueError):
            p.request("W1", "DIVERGING")
        p.update(1, "W1", "MOVING")
        self.assertFalse(p.finish("W1", number + 1))
        self.assertTrue(p.finish("W1", number))
        self.assertFalse(p.state("W1").operable)
        p.update(1, "W1", "DIVERGING")
        self.assertEqual(p.state("W1"), State("DIVERGING"))
        p.update(1, "W1", "FAULT")
        self.assertFalse(p.state("W1").operable)

    def test_loss_and_restart(self):
        p = self.panel
        p.update(1, "R9", "A_TO_B", synced=True)
        old = p.request("R9", "B_TO_A")
        self.now = self.plan.freshness_ms
        self.assertFalse(p.update(1, "R9", "B_TO_A"))
        with self.assertRaises(ValueError):
            p.request("R9", "A_TO_B")
        p.update(1, "R9", "NEUTRAL", synced=True)
        self.assertEqual(p.state("R9"), State("NEUTRAL"))
        p.request("R9", "A_TO_B")
        self.assertFalse(p.finish("R9", old))
        p.update(1, "S1", "FREI", synced=True)
        p.update(4, "B4", "OCCUPIED", synced=True)
        p.disconnect(1)
        self.assertEqual(p.state("R9"), State())
        self.assertEqual(p.state("S1"), State())
        self.assertFalse(p.update(1, "S1", "FREI"))
        self.assertEqual(p.state("B4").actual, "OCCUPIED")

    def test_invalid_routes(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "plan.json"
            for change in ({"id": 2}, {"end": "G2"}, {"start": "W2"},
                           {"end": "AZ101"}, {"start": "missing"}):
                data = json.loads(EXAMPLE.read_text())
                data["routes"][0].update(change)
                path.write_text(json.dumps(data))
                with self.assertRaises(ValueError):
                    load_plan(path)

    def test_mosaic_and_signal_orientation(self):
        for x, y in self.plan.layout.values():
            self.assertEqual((x % 80, y % 76), (40, 38))
        self.assertEqual(self.plan.elements["S1"].facing, "right")
        self.assertEqual(self.plan.elements["S2"].facing, "left")
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "plan.json"
            for name, facing in (("G1", "left"), ("S1", "up")):
                data = json.loads(EXAMPLE.read_text())
                next(e for e in data["elements"] if e["name"] == name)["facing"] = facing
                path.write_text(json.dumps(data))
                with self.assertRaises(ValueError):
                    load_plan(path)
