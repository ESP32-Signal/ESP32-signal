"""Transport-independent display state. No bus access or movement authority."""
import json
from dataclasses import dataclass
from types import MappingProxyType
from typing import Optional


SECTION = ("FREE", "OCCUPIED", "FAULT")
VALUES = {
    "track": SECTION, "shunt": SECTION, "block": SECTION,
    "point": ("STRAIGHT", "DIVERGING", "MOVING", "FAULT"),
    "signal": ("HALT", "FREI", "FREI_REDUCED", "SHUNTING"),
    "counter": ("VALID", "PARTIAL", "FAULT"),
    "direction": ("NEUTRAL", "A_TO_B", "B_TO_A", "DRAIN_A_TO_B",
                  "DRAIN_B_TO_A", "CHANGE_PENDING", "FAULT"),
}
TARGETS = {"point": ("STRAIGHT", "DIVERGING"),
           "signal": ("HALT",), "direction": ("A_TO_B", "B_TO_A")}


def require(condition, field):
    if not condition:
        raise ValueError(f"Invalid panel configuration: {field}")


def unique_object(pairs):
    result = dict(pairs)
    require(len(result) == len(pairs), "duplicate JSON key")
    return result


def positive(value, limit=65535):
    return type(value) is int and 1 <= value <= limit


@dataclass(frozen=True)
class Element:
    name: str
    kind: str
    id: int
    source: Optional[int]
    next: tuple
    facing: Optional[str] = None


@dataclass(frozen=True)
class Plan:
    routes: MappingProxyType
    line: int
    station: int
    freshness_ms: int
    elements: MappingProxyType
    layout: MappingProxyType


def load_plan(path):
    with open(path, encoding="utf-8") as file:
        data = json.load(file, object_pairs_hook=unique_object)
    require(isinstance(data, dict) and set(data) - {"layout", "routes"} == {
        "version", "line", "station", "freshness_ms", "elements"}, "fields")
    require(positive(data["version"], 1), "version")
    for key in ("line", "station", "freshness_ms"):
        require(positive(data[key]), key)
    rows = data["elements"]
    require(isinstance(rows, list) and rows, "elements")
    elements = {}
    identities = set()
    for row in rows:
        require(isinstance(row, dict) and set(row) - {"facing"} == {
            "name", "kind", "id", "source", "next"}, "element fields")
        name, kind, number = row["name"], row["kind"], row["id"]
        require(isinstance(name, str) and name.strip() and not name.startswith("@") and name not in elements, "name")
        require(isinstance(kind, str) and kind in VALUES, name)
        limit = {"point": 3, "signal": 2, "track": 255}.get(kind, 65535)
        identity = ("section" if kind in ("block", "shunt") else kind, number)
        require(positive(number, limit) and identity not in identities, name)
        identities.add(identity)
        source = row["source"]
        require(source is None or positive(source, 254), name)
        links = row["next"]
        require(isinstance(links, list) and all(isinstance(n, str) for n in links)
                and len(set(links)) == len(links) and name not in links, name)
        if kind == "direction":
            require(number == data["line"] and not links, name)
        facing = None
        if kind == "signal":
            facing = row.get("facing", "right" if number == 1 else "left")
            require(facing in ("left", "right"), name)
        else:
            require("facing" not in row, name)
        elements[name] = Element(name, kind, number, source, tuple(links), facing)
    graph = {n: set() for n, e in elements.items() if e.kind != "direction"}
    require(graph, "track plan")
    for name in graph:
        for other in elements[name].next:
            require(other in graph and other not in graph[name], name)
            graph[name].add(other)
            graph[other].add(name)
    todo, seen = {next(iter(graph))}, set()
    while todo:
        node = todo.pop()
        seen.add(node)
        todo.update(graph[node] - seen)
    require(len(seen) == len(graph), "disconnected track plan")
    layout = data.get("layout", {})
    if "layout" in data:
        require(isinstance(layout, dict) and layout.keys() == elements.keys(), "layout")
        positions = set()
        for name, pos in layout.items():
            require(isinstance(pos, list) and len(pos) == 2
                    and all(type(n) is int for n in pos)
                    and 65 <= pos[0] <= 1215 and 75 <= pos[1] <= 305
                    and tuple(pos) not in positions, name)
            positions.add(tuple(pos))
            layout[name] = tuple(pos)
    routes = {}
    definitions = data.get("routes", [])
    require(isinstance(definitions, list), "routes")
    for route in definitions:
        require(isinstance(route, dict) and set(route) == {"id", "start", "end"}, "route")
        start, end = route["start"], route["end"]
        require(all(isinstance(n, str) and n in elements for n in (start, end)), "route keys")
        require(elements[start].kind == "signal" and
                elements[end].kind in ("track", "direction", "shunt"), "route types")
        pair = frozenset((start, end))
        require(positive(route["id"]) and route["id"] not in routes
                and pair not in routes.values(), "duplicate route")
        routes[route["id"]] = pair
    return Plan(MappingProxyType(routes), data["line"], data["station"], data["freshness_ms"],
                MappingProxyType(elements), MappingProxyType(layout))


@dataclass(frozen=True)
class State:
    actual: str = "UNKNOWN"
    target: Optional[str] = None
    pending: Optional[int] = None

    @property
    def operable(self):
        return self.pending is None and self.actual in (
            "STRAIGHT", "DIVERGING", "NEUTRAL", "A_TO_B", "B_TO_A",
            "HALT", "FREI", "FREI_REDUCED", "SHUNTING")


class Panel:
    """Single event loop. clock returns monotonic milliseconds."""

    def __init__(self, plan, clock):
        self.plan = plan
        self.clock = clock
        self._reports = {}
        self._pending = {}
        self._number = 0

    def disconnect(self, source):
        for name, element in self.plan.elements.items():
            if element.source == source:
                self._reports.pop(name, None)
                self._pending.pop(name, None)

    def state(self, name):
        if name not in self.plan.elements:
            raise KeyError(name)
        report = self._reports.get(name)
        if report is None:
            return State()
        timestamp, actual = report
        if not 0 <= self.clock() - timestamp < self.plan.freshness_ms:
            self._reports.pop(name)
            self._pending.pop(name, None)
            return State()
        target, number = self._pending.get(name, (None, None))
        return State(actual, target, number)

    def update(self, source, name, actual, *, synced=False):
        """Only ordered, validated feedback. First report after loss needs sync."""
        element = self.plan.elements[name]
        if not positive(source, 254) or source != element.source:
            return False
        previous = self.state(name)
        if actual == "UNKNOWN" or actual not in VALUES[element.kind]:
            self._reports.pop(name, None)
            self._pending.pop(name, None)
            return False
        if previous.actual == "UNKNOWN" and synced is not True:
            return False
        if actual == "FAULT":
            self._pending.pop(name, None)
        self._reports[name] = (self.clock(), actual)
        return True

    def request(self, name, target):
        """Record one local intent. Never transmit or retry."""
        kind = self.plan.elements[name].kind
        if target not in TARGETS.get(kind, ()) or not self.state(name).operable:
            raise ValueError("Unavailable or invalid target")
        self._number += 1
        self._pending[name] = (target, self._number)
        return self._number

    def finish(self, name, number):
        """Terminal result or command timeout. Never infer actual state."""
        if positive(number, self._number) and self.state(name).pending == number:
            del self._pending[name]
            return True
        return False
