"""Run with make check-gui in the PySide6 environment."""
import unittest

from PySide6.QtCore import QPoint, Qt
from PySide6.QtGui import QGuiApplication
from PySide6.QtTest import QTest

from digital_panel.gui import HERE, create_view, make_panel
from digital_panel.model import Panel, load_plan
from digital_panel.simulation import Simulation


def items(item):
    yield item
    for child in item.childItems():
        yield from items(child)


class ViewTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QGuiApplication([])
        cls.plan = load_plan(HERE / "example.json")

    def show(self, model, preview=False, dev_mouse=False, simulation=None):
        self.view = create_view(model, preview, dev_mouse, simulation)
        self.addCleanup(self.view.close)
        self.view.show()
        self.assertTrue(QTest.qWaitForWindowExposed(self.view))
        self.assertFalse(self.view.grabWindow().isNull())
        return self.view.rootObject()

    def test_preview(self):
        panel = make_panel(self.plan, True)
        root = self.show(panel, True)
        self.assertTrue(root.property("preview"))
        self.assertEqual(len(self.view.display_model.rows), len(self.plan.elements))
        QTest.mouseClick(self.view, Qt.LeftButton, pos=QPoint(280, 207))
        row = self.view.display_model.rows[root.property("selected")]
        self.assertEqual((row["name"], row["label"], row["target"], row["order"]),
                         ("W1", "Gerade", "Abzweig", "Offen · #1"))
        QTest.keyClick(self.view, Qt.Key_F11)
        QTest.qWait(50)
        self.assertTrue(self.view.windowStates() & Qt.WindowFullScreen)
        QTest.keyClick(self.view, Qt.Key_F11)
        QTest.qWait(50)
        self.assertFalse(self.view.windowStates() & Qt.WindowFullScreen)

    def test_expiry(self):
        now = 0
        panel = Panel(self.plan, lambda: now)
        self.show(panel)
        display = self.view.display_model
        self.assertTrue(all(r["actual"] == "UNKNOWN" for r in display.rows))
        self.assertEqual(display.rows[0]["label"], "Unüberwacht")
        panel.update(3, "B2", "FREE", synced=True)
        QTest.qWait(180)
        self.assertIn("Frei", [r["label"] for r in display.rows])
        now = self.plan.freshness_ms
        QTest.qWait(180)
        self.assertNotIn("Frei", [r["label"] for r in display.rows])

    def test_touch(self):
        self.show(make_panel(self.plan, True), True)
        intents = []
        self.view.recognized.connect(intents.append)
        device = QTest.createTouchDevice()
        touch = QTest.touchEvent(self.view, device)
        touch.press(0, QPoint(680, 184)).commit()
        touch.stationary(0).press(1, QPoint(120, 207)).commit()
        QTest.qWait(350)
        self.assertEqual([i.action for i in intents], ["ROUTE"])
        touch.release(0, QPoint(680, 184)).release(1, QPoint(120, 207)).commit()
        touch.press(0, QPoint(94, 508)).press(1, QPoint(200, 283)).commit()
        QTest.qWait(200)
        self.assertEqual([i.action for i in intents], ["ROUTE", "WGT"])
        touch.release(0, QPoint(94, 508)).release(1, QPoint(200, 283)).commit()

    def test_mouse_requires_flag(self):
        for enabled in (False, True):
            self.show(make_panel(self.plan, True), True, enabled)
            intents = []
            self.view.recognized.connect(intents.append)
            QTest.mousePress(self.view, Qt.LeftButton, pos=QPoint(680, 184))
            QTest.mouseMove(self.view, QPoint(120, 207))
            QTest.mousePress(self.view, Qt.RightButton, pos=QPoint(120, 207))
            QTest.qWait(220)
            QTest.mouseRelease(self.view, Qt.RightButton, pos=QPoint(120, 207))
            QTest.mouseRelease(self.view, Qt.LeftButton, pos=QPoint(120, 207))
            self.assertEqual(len(intents), int(enabled))
            root = self.view.rootObject()
            self.assertEqual(root.property("confirmed"), enabled)
            self.assertEqual(root.property("testCount"), int(enabled))
            if enabled:
                self.assertIn("S2 → G1", root.property("feedback"))
                QTest.mousePress(self.view, Qt.LeftButton, pos=QPoint(94, 508))
                self.assertIn("WGT gehalten", root.property("feedback"))
                QTest.mousePress(self.view, Qt.RightButton, pos=QPoint(200, 283))
                QTest.qWait(220)
                QTest.mouseRelease(self.view, Qt.RightButton, pos=QPoint(200, 283))
                QTest.mouseRelease(self.view, Qt.LeftButton, pos=QPoint(200, 283))
                self.assertEqual(root.property("testCount"), 2)
                self.assertIn("WGT · W2", root.property("feedback"))
            self.view.close()

    def test_slide_off_cancels(self):
        self.show(make_panel(self.plan, True), True)
        intents = []
        self.view.recognized.connect(intents.append)
        device = QTest.createTouchDevice()
        touch = QTest.touchEvent(self.view, device)
        touch.press(0, QPoint(680, 184)).press(1, QPoint(120, 207)).commit()
        touch.stationary(0).move(1, QPoint(450, 380)).commit()
        touch.stationary(0).move(1, QPoint(120, 207)).commit()
        QTest.qWait(230)
        self.assertEqual(intents, [])
        self.assertTrue(self.view.gesture.locked)
        touch.release(0, QPoint(680, 184)).release(1, QPoint(120, 207)).commit()

    def test_simulation(self):
        panel = make_panel(self.plan, False)
        sim = Simulation(panel)
        root = self.show(panel, dev_mouse=True, simulation=sim)
        QTest.mousePress(self.view, Qt.LeftButton, pos=QPoint(680, 184))
        QTest.mousePress(self.view, Qt.RightButton, pos=QPoint(120, 207))
        QTest.qWait(240)
        QTest.mouseRelease(self.view, Qt.RightButton, pos=QPoint(120, 207))
        QTest.mouseRelease(self.view, Qt.LeftButton, pos=QPoint(120, 207))
        self.assertEqual(panel.state("S2").actual, "FREI")
        self.assertTrue(root.property("simulation"))
        self.assertIn("W1", sim.path)
        QTest.keyClick(self.view, Qt.Key_F11)
        QTest.qWait(60)
        self.assertTrue(self.view.windowStates() & Qt.WindowFullScreen)
        QTest.keyClick(self.view, Qt.Key_F11)
        QTest.qWait(60)
        for online in (False, True):
            QTest.mouseClick(self.view, Qt.LeftButton, pos=QPoint(800, 425))
            self.assertEqual(sim.online, online)
        self.assertTrue(sim.blocked)
        self.assertEqual(panel.state("S2").actual, "HALT")
        QTest.mouseClick(self.view, Qt.LeftButton, pos=QPoint(960, 425))
        self.assertFalse(sim.blocked)
        QTest.mouseClick(self.view, Qt.LeftButton, pos=QPoint(640, 425))
        self.assertEqual(panel.state("AZ104").actual, "FAULT")

    def test_signal_positions_and_keys(self):
        root = self.show(make_panel(self.plan, True), True)

        heads = {item.objectName(): item for item in items(root) if item.isVisible()}
        for name, angle in (("S1", 0), ("S2", 180)):
            head = heads["signal-" + name]
            self.assertEqual(head.rotation(), angle)
            foot = heads["foot-" + name]
            self.assertLess(foot.width(), foot.height())
            self.assertLess(foot.x(), head.width() / 2)
            if angle == 0:
                self.assertGreater(head.y(), 6)
            else:
                self.assertLess(head.y() + head.height(), -6)
            x, y = self.plan.layout[name]
            self.assertEqual(root.hit(x, 93 + y + head.y() + head.height() / 2), name)

    def test_direction_field(self):
        panel = Panel(self.plan, lambda: 0)
        root = self.show(panel, dev_mouse=True, simulation=Simulation(panel))
        x, y = self.plan.layout["R9"]
        y += 93
        self.assertEqual(root.hit(x + 24, y + 22), "R9")
        self.assertEqual(root.hit(x - 80, y), "B4")
        self.assertEqual(root.hit(x + 80, y), "AZ105")
        QTest.mousePress(self.view, Qt.LeftButton, pos=QPoint(660, 504))
        QTest.mousePress(self.view, Qt.RightButton, pos=QPoint(x + 24, y + 22))
        QTest.qWait(220)
        self.assertIn("RWT · R9", root.property("feedback"))
        QTest.mouseRelease(self.view, Qt.RightButton, pos=QPoint(x + 24, y + 22))
        QTest.mouseRelease(self.view, Qt.LeftButton, pos=QPoint(660, 504))
        self.view.display_model.timer.stop()
        for value in ("B_TO_A", "A_TO_B", "NEUTRAL", "DRAIN_A_TO_B", "DRAIN_B_TO_A",
                      "CHANGE_PENDING", "FAULT", "UNKNOWN"):
            panel.update(1, "R9", value, synced=True)
            self.view.display_model.refresh()
            lamps = {item.objectName(): item.property("lit") for item in items(root)
                     if item.objectName() in ("toA", "toB")}
            self.assertEqual(lamps, {"toA": value == "B_TO_A", "toB": value == "A_TO_B"})
