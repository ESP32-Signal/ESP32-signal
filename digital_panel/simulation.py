"""Local, deterministic station exercise. All times are monotonic milliseconds."""
import json
from pathlib import Path

from .model import require, unique_object


class Simulation:
    def __init__(self, panel, path=Path(__file__).with_name("scenario.json")):
        self.panel = panel
        self.elements = panel.plan.elements
        with open(path, encoding="utf-8") as file:
            config = json.load(file, object_pairs_hook=unique_object)
        require(isinstance(config, dict) and set(config) == {
            "blocks", "area", "direction", "entry", "exit", "fault", "tracks"}, "scenario")
        self.blocks = config["blocks"]
        self.tracks = config["tracks"]
        self.area = config["area"]
        self.direction = config["direction"]
        self.entry = config["entry"]
        self.exit = config["exit"]
        self.fault = config["fault"]

        def check(name, kind):
            require(isinstance(name, str) and name in self.elements
                    and self.elements[name].kind == kind, kind)

        check(self.area, "shunt")
        check(self.direction, "direction")
        check(self.entry, "signal")
        check(self.exit, "signal")
        check(self.fault, "counter")
        require(self.entry != self.exit, "signals")
        require(isinstance(self.blocks, list) and self.blocks, "blocks")
        for name in self.blocks:
            check(name, "block")
        require(len(set(self.blocks)) == len(self.blocks), "duplicate block")
        require(isinstance(self.tracks, dict) and self.tracks, "tracks")
        for name, points in self.tracks.items():
            check(name, "track")
            require(isinstance(points, dict) and points, "points")
            for point, position in points.items():
                check(point, "point")
                require(position in ("STRAIGHT", "DIVERGING"), "position")
        # Follow the drawing from a platform toward its station signals.
        self.paths = {}
        for track, positions in self.tracks.items():
            path = [track]
            while path[-1] != self.entry:
                links = self.elements[path[-1]].next
                require(len(links) == 1 and links[0] not in path, "station path")
                path.append(links[0])
            require(self.exit in path and self.area in path and
                    set(positions) == {n for n in path if self.elements[n].kind == "point"},
                    "station path elements")
            self.paths[track] = path
        self.reset()

    def reset(self):
        for e in self.elements.values():
            if e.source:
                self.panel.disconnect(e.source)
        self.values = {n: "VALID" for n, e in self.elements.items() if e.kind == "counter"}
        self.values.update({n: "STRAIGHT" for n, e in self.elements.items() if e.kind == "point"})
        self.values.update({b: "FREE" for b in self.blocks})
        self.values.update({self.entry: "HALT", self.exit: "HALT", self.area: "FREE",
                            self.direction: "B_TO_A", self.blocks[0]: "OCCUPIED"})
        require(all(self.elements[n].source for n in self.values), "missing feedback source")
        self.online = True
        self.blocked = False
        self.locks = set()
        self.path = []
        self.pending = {}
        self.parked = None
        self.task = None
        self.signal = None
        self.message = f"Zug vor {self.entry} · Einfahrt wählen"
        self.publish(sync=True)

    def publish(self, sync=False):
        for name, value in self.values.items():
            self.panel.update(self.elements[name].source, name, value, synced=sync)

    def stop(self, reason):
        self.blocked = self.blocked or self.task is not None
        self.task = None
        self.values[self.entry] = self.values[self.exit] = "HALT"
        for name, number in self.pending.items():
            self.panel.finish(name, number)
            self.values[name] = "FAULT"
        self.pending.clear()
        self.message = reason + (" · gesperrt bis Reset" if self.blocked else "")

    def control(self, action):
        if action == "reset":
            self.reset()
        elif action == "link":
            if self.online:
                self.stop("Verbindung verloren")
                self.online = False
                for e in self.elements.values():
                    if e.source:
                        self.panel.disconnect(e.source)
            else:
                self.online = True
                self.publish(sync=True)
                self.message = "Synchronisiert" + (" · gesperrt bis Reset" if self.blocked else "")
        elif self.online and action == "fault":
            if self.values[self.fault] == "FAULT":
                self.values[self.fault] = "VALID"
                self.message = "Störung behoben" + (" · gesperrt bis Reset" if self.blocked else "")
            else:
                self.stop(f"Störung {self.fault}")
                self.values[self.fault] = "FAULT"
            self.publish()
        elif action == "train" and self.ready():
            if self.parked or self.values[self.direction] != "B_TO_A" or not self.clear():
                self.message = "Zug benötigt freie Strecke und B → A"
            else:
                self.start(self.travel(list(reversed(self.blocks)), True))

    def clear(self):
        return all(self.values[n] == "FREE" for n in self.blocks + [self.area])

    def ready(self):
        self.tick()
        return (self.online and not self.blocked and self.task is None
                and self.values[self.fault] != "FAULT")

    def tick(self):
        if not self.online:
            return
        if any(self.panel.state(n).actual != v for n, v in self.values.items()):
            self.control("link")
            return
        if self.task and self.panel.clock() >= self.due:
            self.advance()
        self.publish()

    def start(self, steps):
        self.task = steps
        self.advance()
        self.publish()

    def advance(self):
        try:
            self.due = self.panel.clock() + next(self.task)
        except StopIteration:
            self.task = None
            self.path = []
            self.signal = None

    def command(self, intent):
        action = intent.action
        if not self.online or self.blocked:
            return
        if action in ("HaGT", "FRT"):
            if self.signal and self.elements[self.signal].id == intent.object_id:
                self.stop("Halt angefordert")
                self.publish()
            else:
                self.message = "Keine zugehörige Fahrstraße"
            return
        if not self.ready():
            return
        if action == "ROUTE":
            pair = self.panel.plan.routes.get(intent.object_id, set())
            incoming = self.entry in pair
            track = next((n for n in pair if n in self.tracks), None) if incoming else self.parked
            valid = (incoming and not self.parked and self.values[self.direction] == "B_TO_A"
                     and self.values[self.blocks[0]] == "OCCUPIED" and self.values[self.area] == "FREE")
            if not incoming:
                valid = (pair == {self.exit, self.direction} and self.clear()
                         and self.values[self.direction] == "A_TO_B")
            if not valid or not track:
                self.message = "Fahrstraße abgelehnt · Zug und Richtung prüfen"
            elif self.locks.intersection(self.tracks[track]):
                self.message = "Weiche manuell gesperrt"
            else:
                self.start(self.route(track, incoming))
        elif action == "RWT" and intent.object_id == self.elements[self.direction].id:
            if self.clear():
                self.start(self.reverse())
            else:
                self.message = "Richtungswechsel gesperrt · Strecke belegt"
        else:
            point = next((n for n, e in self.elements.items()
                          if e.kind == "point" and e.id == intent.object_id), None)
            if not point:
                return
            if action == "WGT" and point not in self.locks:
                target = "DIVERGING" if self.values[point] == "STRAIGHT" else "STRAIGHT"
                self.start(self.move({point: target}))
            elif action == "WSpT":
                self.locks.add(point)
                self.message = f"{point} gesperrt"
            elif action == "WESpT":
                self.locks.discard(point)
                self.message = f"{point} entsperrt"
            else:
                self.message = f"{point} gesperrt"

    def move(self, positions):
        for point, target in positions.items():
            if self.values[point] != target:
                self.pending[point] = self.panel.request(point, target)
                self.values[point] = "MOVING"
        if self.pending:
            self.message = "Weichen laufen"
            yield 900
            for point, number in self.pending.items():
                self.values[point] = positions[point]
                self.panel.finish(point, number)
            self.pending.clear()
            self.message = "Endlage erreicht"

    def reverse(self):
        target = "A_TO_B" if self.values[self.direction] == "B_TO_A" else "B_TO_A"
        self.pending[self.direction] = self.panel.request(self.direction, target)
        self.values[self.direction] = "DRAIN_" + self.values[self.direction]
        self.message = "Richtungswechsel"
        yield 900
        self.values[self.direction] = "CHANGE_PENDING"
        yield 900
        self.values[self.direction] = target
        self.panel.finish(self.direction, self.pending.pop(self.direction))
        self.message = "Richtungswechsel abgeschlossen"
        if target == "A_TO_B" and self.parked:
            self.message = f"Ausfahrt wählen · {self.exit} + {self.direction}"
        elif target == "B_TO_A" and not self.parked:
            self.message = "Neuen Zug einsetzen"

    def route(self, track, incoming):
        self.signal = self.entry if incoming else self.exit
        positions = self.tracks[track]
        yield from self.move(positions)
        self.path = self.paths[track]
        self.values[self.signal] = "FREI_REDUCED" if "DIVERGING" in positions.values() else "FREI"
        self.message = f"Fahrstraße verschlossen · {track}"
        yield 1800
        self.values[self.signal] = "HALT"
        self.values[self.area] = "OCCUPIED"
        self.parked = None
        self.message = "Zug im Verschubbereich"
        yield 1000
        if incoming:
            self.values[self.blocks[0]] = "FREE"
            yield 1200
            self.values[self.area] = "FREE"
            self.parked = track
            self.message = f"Zug auf {track} · Richtung wechseln"
        else:
            yield from self.travel(self.blocks, False)

    def travel(self, blocks, incoming):
        previous = None if incoming else self.area
        for block in blocks:
            self.values[block] = "OCCUPIED"
            self.message = f"Zug in {block}"
            if previous:
                yield 850
                self.values[previous] = "FREE"
            yield 1300
            previous = block
        if incoming:
            self.message = f"Zug vor {self.entry} · Einfahrt wählen"
        else:
            self.values[previous] = "FREE"
            self.message = "Zug ausgefahren · Richtung wechseln"
