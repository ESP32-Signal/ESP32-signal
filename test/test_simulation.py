import unittest
from pathlib import Path

from digital_panel.controls import Intent
from digital_panel.model import Panel, load_plan
from digital_panel.simulation import Simulation


class SimulationTest(unittest.TestCase):
    def setUp(self):
        plan = load_plan(Path(__file__).resolve().parents[1] / "digital_panel/example.json")
        self.now = 0
        self.panel = Panel(plan, lambda: self.now)
        self.sim = Simulation(self.panel)

    def advance(self, ms):
        for _ in range(ms // 50):
            self.now += 50
            self.sim.tick()

    def send(self, action, number):
        self.sim.command(Intent(action, number, ""))

    def actual(self, name):
        return self.panel.state(name).actual

    def test_round_trip(self):
        self.send("RWT", 9)
        self.assertEqual(self.actual("R9"), "B_TO_A")
        self.send("ROUTE", 4)
        self.assertEqual(self.actual("W2"), "MOVING")
        self.assertEqual(self.actual("S2"), "HALT")
        self.advance(900)
        self.assertEqual(self.actual("W1"), "DIVERGING")
        self.assertEqual(self.actual("S2"), "FREI_REDUCED")
        self.send("WGT", 1)
        self.assertEqual(self.actual("W1"), "DIVERGING")
        self.advance(1800)
        self.assertEqual(self.actual("S2"), "HALT")
        self.assertEqual(self.actual("V1"), "OCCUPIED")
        self.advance(2200)
        self.assertEqual(self.sim.parked, "G3")
        self.assertEqual(self.actual("G3"), "UNKNOWN")
        self.send("ROUTE", 2)
        self.assertEqual(self.actual("S1"), "HALT")
        self.send("RWT", 9)
        self.assertEqual(self.actual("R9"), "DRAIN_B_TO_A")
        self.advance(900)
        self.assertEqual(self.actual("R9"), "CHANGE_PENDING")
        self.advance(900)
        self.assertEqual(self.actual("R9"), "A_TO_B")
        self.send("ROUTE", 2)
        self.assertEqual(self.actual("S1"), "FREI_REDUCED")
        self.advance(5000)
        self.assertEqual(self.actual("B2"), "OCCUPIED")
        self.assertEqual(self.actual("B3"), "OCCUPIED")
        self.advance(5000)
        self.assertTrue(self.sim.clear())
        self.send("RWT", 9)
        self.advance(1800)
        self.sim.control("train")
        self.assertEqual(self.actual("B4"), "OCCUPIED")
        self.advance(6500)
        self.assertEqual(self.actual("B2"), "OCCUPIED")
        self.assertIsNone(self.sim.task)

    def test_manual_locks(self):
        self.send("WSpT", 1)
        self.send("WGT", 1)
        self.send("ROUTE", 1)
        self.assertEqual(self.actual("W1"), "STRAIGHT")
        self.assertEqual(self.actual("S2"), "HALT")
        self.send("WESpT", 1)
        self.send("WGT", 1)
        self.assertEqual(self.panel.state("W1").target, "DIVERGING")
        self.advance(900)
        self.assertEqual(self.actual("W1"), "DIVERGING")
        self.assertIsNone(self.panel.state("W1").pending)

    def test_loss_during_motion(self):
        self.send("ROUTE", 4)
        self.sim.control("link")
        self.assertEqual(self.actual("B2"), "UNKNOWN")
        self.assertEqual(self.actual("S2"), "UNKNOWN")
        self.assertIsNone(self.panel.state("W2").pending)
        self.sim.control("link")
        self.advance(5000)
        self.assertEqual(self.actual("S2"), "HALT")
        self.assertEqual(self.actual("W2"), "FAULT")
        self.assertTrue(self.sim.blocked)
        self.sim.control("reset")
        self.assertEqual(self.actual("S2"), "HALT")
        self.assertFalse(self.sim.blocked)

    def test_fault_and_cancel(self):
        for action in ("fault", "HaGT", "FRT"):
            self.sim.reset()
            self.send("ROUTE", 1)
            self.assertEqual(self.actual("S2"), "FREI")
            if action == "fault":
                self.sim.control("fault")
                self.assertEqual(self.actual("AZ104"), "FAULT")
                self.sim.control("fault")
            else:
                self.send(action, 2)
            self.assertEqual(self.actual("S2"), "HALT")
            self.send("ROUTE", 1)
            self.advance(5000)
            self.assertEqual(self.actual("B2"), "OCCUPIED")
            self.assertTrue(self.sim.blocked)

    def test_expiry_before_clearance(self):
        self.send("ROUTE", 3)
        self.now += self.panel.plan.freshness_ms
        self.sim.tick()
        self.assertFalse(self.sim.online)
        self.sim.control("link")
        self.assertEqual(self.actual("S2"), "HALT")
        self.assertTrue(self.sim.blocked)

    def test_interrupted_reversal_and_restart(self):
        self.send("ROUTE", 1)
        self.advance(4100)
        self.send("RWT", 9)
        self.advance(950)
        self.sim.control("link")
        self.assertEqual(self.actual("R9"), "UNKNOWN")
        self.sim.control("link")
        self.advance(2000)
        self.assertEqual(self.actual("R9"), "FAULT")
        self.send("ROUTE", 2)
        self.assertEqual(self.actual("S1"), "HALT")
        self.sim.reset()
        self.assertEqual(self.actual("R9"), "B_TO_A")
        self.assertIsNone(self.panel.state("R9").pending)
        self.assertIsNone(self.sim.parked)
        self.assertIsNone(self.sim.task)

    def test_missing_counter_before_request(self):
        self.panel.disconnect(4)
        self.send("ROUTE", 1)
        self.assertFalse(self.sim.online)
        self.assertEqual(self.actual("S2"), "UNKNOWN")
        self.sim.control("link")
        self.advance(3000)
        self.assertEqual(self.actual("S2"), "HALT")
        self.assertEqual(self.actual("B2"), "OCCUPIED")
