"""Offline Qt Quick panel. Run with python -m digital_panel.gui."""
import argparse
from pathlib import Path
from time import monotonic_ns

from PySide6.QtCore import QEvent, Qt, QObject, Property, QTimer, QUrl, Signal
from PySide6.QtGui import QEventPoint, QGuiApplication
from PySide6.QtQuick import QQuickView

from .simulation import Simulation
from .controls import GROUPS, Gesture
from .model import Panel, load_plan

HERE = Path(__file__).parent
KINDS = dict(track="Gleis", point="Weiche", signal="Signal", counter="Achszähler",
             block="Streckenblock", shunt="Verschubbereich", direction="Fahrtrichtung")
LABELS = dict(UNKNOWN="Unbekannt", FREE="Frei", OCCUPIED="Belegt", FAULT="Störung",
              STRAIGHT="Gerade", DIVERGING="Abzweig", MOVING="Umlauf", HALT="Halt",
              FREI="Fahrt", FREI_REDUCED="Langsamfahrt", SHUNTING="Verschub",
              VALID="Gültig", PARTIAL="Teilpassage", NEUTRAL="Neutral",
              A_TO_B="A → B", B_TO_A="B → A", DRAIN_A_TO_B="Räumen A → B",
              DRAIN_B_TO_A="Räumen B → A", CHANGE_PENDING="Wechsel läuft")
PREVIEW = dict(W1="STRAIGHT", W2="DIVERGING", S1="HALT", S2="FREI_REDUCED",
               AZ101="VALID", AZ102="PARTIAL", AZ103="VALID", AZ104="FAULT",
               AZ105="VALID", V1="FREE", B2="OCCUPIED", B3="OCCUPIED",
               B4="UNKNOWN", R9="DRAIN_A_TO_B")


def make_panel(plan, preview):
    if not plan.layout:
        raise ValueError("Für die Anzeige fehlt layout im Spurplan")
    panel = Panel(plan, (lambda: 0) if preview else lambda: monotonic_ns() // 1_000_000)
    if preview:
        for name, actual in PREVIEW.items():
            panel.update(plan.elements[name].source, name, actual, synced=True)
        panel.request("W1", "DIVERGING")
    return panel


class Display(QObject):
    changed = Signal()

    def __init__(self, panel):
        super().__init__()
        self.panel = panel
        plan = panel.plan
        self.edges = [dict(start=name, end=n, x=x, y=y, dx=plan.layout[n][0]-x, dy=plan.layout[n][1]-y)
                      for name, (x, y) in plan.layout.items()
                      for n in plan.elements[name].next]
        self._rows = []
        self.refresh()
        self.timer = QTimer(self)
        self.timer.timeout.connect(self.refresh)
        self.timer.start(100)

    @Property("QVariantList", notify=changed)
    def rows(self):
        return self._rows

    def refresh(self):
        rows = []
        for name, e in self.panel.plan.elements.items():
            state = self.panel.state(name)
            x, y = self.panel.plan.layout[name]
            rows.append(dict(name=name, kind=e.kind, title=KINDS[e.kind], x=x, y=y,
                             facing=e.facing or "",
                             source=str(e.source) if e.source else "Nicht überwacht",
                             actual=state.actual, label=LABELS[state.actual] if e.source else "Unüberwacht",
                             target=LABELS.get(state.target, "–"),
                             order=f"Offen · #{state.pending}" if state.pending else "–"))
        if rows != self._rows:
            self._rows = rows
            self.changed.emit()


class PanelView(QQuickView):
    recognized = Signal(object)

    def __init__(self, panel, preview, dev_mouse, simulation):
        super().__init__()
        self.simulation = simulation
        self.last_scenario = None
        self.gesture = Gesture(panel, preview or bool(simulation))
        if simulation:
            self.recognized.connect(simulation.command)
        self.dev_mouse = dev_mouse
        self.test_count = 0
        self.mouse = {}
        self.touch = {}
        self.hold = QTimer(self)
        self.hold.setInterval(10)
        self.hold.timeout.connect(self.evaluate)

    def refresh_simulation(self):
        sim = self.simulation
        sim.tick()
        root = self.rootObject()
        state = dict(online=sim.online, message=sim.message,
                     fault=sim.values[sim.fault] == "FAULT",
                     path=sim.path if sim.online and not sim.blocked else [],
                     locks=list(sim.locks) if sim.online else [],
                     parked=sim.parked if sim.online else "")
        if self.last_scenario != state:
            self.last_scenario = state
            root.setProperty("scenario", state)
        self.display_model.refresh()

    def evaluate(self):
        contacts = {**self.mouse, **self.touch}
        if self.simulation and any(key.startswith("@sim:") for key in contacts.values()):
            if not self.gesture.contacts and len(contacts) == 1:
                self.simulation.control(next(iter(contacts.values()))[5:])
                self.refresh_simulation()
                self.rootObject().setProperty("testKeys", [])
            self.gesture.stop("Zwei Tasten 150 ms halten")
        if self.mouse and self.touch:
            self.gesture.stop("Eingabearten nicht mischen")
        intent = self.gesture.update(contacts, monotonic_ns() / 1_000_000)
        root = self.rootObject()
        root.setProperty("pressed", list(contacts.values()))
        if intent:
            self.test_count += 1
            root.setProperty("testCount", self.test_count)
            root.setProperty("testKeys", list(contacts.values()))
        elif contacts and not self.gesture.locked:
            root.setProperty("testKeys", [])
        message = self.gesture.message
        if self.dev_mouse and self.mouse and self.gesture.enabled and not self.gesture.locked:
            if len(self.mouse) == 1:
                key = next(iter(self.mouse.values())).lstrip("@")
                message = f"{key} gehalten · zweite Maustaste drücken"
        root.setProperty("feedback", message)
        if self.gesture.intent is None:
            self.hold.stop()
        elif not self.hold.isActive():
            self.hold.start()
        if intent:
            self.recognized.emit(intent)
            if self.simulation:
                self.refresh_simulation()

    def key_at(self, position):
        root = self.rootObject()
        key = root.hit(position.x(), position.y())
        if key in self.gesture.panel.plan.elements:
            root.setProperty("selected", list(self.gesture.panel.plan.elements).index(key))
        return key

    def event(self, event):
        kind = event.type()
        if not hasattr(self, "gesture") or not self.rootObject():
            return super().event(event)
        if kind in (QEvent.TouchCancel, QEvent.WindowDeactivate, QEvent.Hide, QEvent.Resize):
            if self.touch or self.mouse:
                self.gesture.stop("Abgebrochen")
                self.rootObject().setProperty("testKeys", [])
                self.touch.clear()
                self.mouse.clear()
                self.evaluate()
            return super().event(event)
        if kind in (QEvent.TouchBegin, QEvent.TouchUpdate, QEvent.TouchEnd):
            if kind != QEvent.TouchBegin and not self.touch:
                return True
            for point in event.points():
                identity = (event.pointingDevice().systemId(), point.id())
                if point.state() == QEventPoint.Released:
                    self.touch.pop(identity, None)
                else:
                    self.touch[identity] = self.key_at(point.position())
            self.evaluate()
            event.accept()
            return True
        if (self.simulation and not self.dev_mouse and kind == QEvent.MouseButtonPress
                and event.source() == Qt.MouseEventNotSynthesized and not self.touch):
            key = self.key_at(event.position())
            if key.startswith("@sim:"):
                self.simulation.control(key[5:])
                self.refresh_simulation()
                return True
        if (self.dev_mouse and kind in (QEvent.MouseButtonPress, QEvent.MouseButtonRelease,
                                        QEvent.MouseButtonDblClick)
                and event.source() == Qt.MouseEventNotSynthesized):
            button = event.button()
            if kind == QEvent.MouseButtonRelease:
                self.mouse.pop(button, None)
            else:
                self.mouse[button] = self.key_at(event.position())
            self.evaluate()
            return True
        return super().event(event)


def create_view(panel, preview=False, dev_mouse=False, simulation=None):
    view = PanelView(panel, preview, dev_mouse, simulation)
    view.display_model = Display(panel)
    plan = panel.plan
    view.setInitialProperties(dict(groups=list(GROUPS), devMouse=dev_mouse,
                                   simulation=bool(simulation), displayModel=view.display_model,
                                   edges=view.display_model.edges,
                                   station=plan.station, line=plan.line, preview=preview))
    view.setResizeMode(QQuickView.SizeRootObjectToView)
    view.setSource(QUrl.fromLocalFile(str(HERE / "Panel.qml")))
    if view.status() != QQuickView.Ready:
        raise RuntimeError("Panel.qml konnte nicht geladen werden")
    if simulation:
        view.display_model.timer.timeout.disconnect(view.display_model.refresh)
        view.display_model.timer.timeout.connect(view.refresh_simulation)
        view.refresh_simulation()
    view.evaluate()
    view.setTitle("Digitales Stellpult")
    return view


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    parser.add_argument("--plan", type=Path, help="JSON-Spurplan")
    parser.add_argument("--scenario", type=Path, help="JSON-Zuordnung für die Simulation")
    mode.add_argument("--simulate", action="store_true", help="Dynamische Übungsanlage")
    mode.add_argument("--preview", action="store_true", help="Statisches Beispielbild")
    parser.add_argument("--fullscreen", action="store_true")
    parser.add_argument("--dev-mouse", action="store_true", help="Maustasten als Kontakte")
    args = parser.parse_args()
    if args.preview and args.plan:
        parser.error("--preview verwendet den mitgelieferten Beispielplan")
    if args.scenario and not args.simulate:
        parser.error("--scenario benötigt --simulate")
    try:
        panel = make_panel(load_plan(args.plan or HERE / "example.json"), args.preview)
        simulation = Simulation(panel, args.scenario or HERE / "scenario.json") if args.simulate else None
    except (OSError, ValueError) as error:
        parser.error(str(error))
    app = QGuiApplication([])
    view = create_view(panel, args.preview, args.dev_mouse, simulation)
    if args.fullscreen:
        view.showFullScreen()
    else:
        view.show()
    return app.exec()


if __name__ == "__main__":
    raise SystemExit(main())
