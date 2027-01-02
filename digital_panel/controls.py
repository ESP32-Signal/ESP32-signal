"""Recognize local two-contact gestures. No transmission or authority."""
from dataclasses import dataclass

GROUPS = {"WGT": "point", "WSpT": "point", "WESpT": "point",
          "HaGT": "signal", "FRT": "signal", "RWT": "direction"}
OVERLAP_MS = 150


@dataclass(frozen=True)
class Intent:
    action: str
    object_id: int
    description: str


def resolve(panel, keys):
    """Check current feedback again while holding. Group keys have a @ prefix."""
    elements = panel.plan.elements
    names = {k for k in keys if k in elements}
    if len(names) == 2:
        for number, pair in panel.plan.routes.items():
            if pair != names:
                continue
            start = next(n for n in names if elements[n].kind == "signal")
            end = next(n for n in names if n != start)
            if not panel.state(start).operable:
                return None
            # A track is only a destination key, never proof of vacancy.
            kind = elements[end].kind
            if kind == "direction" and not panel.state(end).operable:
                return None
            if kind == "shunt" and panel.state(end).actual != "FREE":
                return None
            return Intent("ROUTE", number, f"Fahrstraße {number} · {start} → {end}")
    if len(names) != 1:
        return None
    name = next(iter(names))
    group_key = next(iter(keys - names), "")
    if not group_key.startswith("@"):
        return None
    group = group_key[1:]
    element = elements[name]
    if GROUPS.get(group) != element.kind or not panel.state(name).operable:
        return None
    if group == "FRT" and not any(name in p for p in panel.plan.routes.values()):
        return None
    return Intent(group, element.id, f"{group} · {name}")


class Gesture:
    def __init__(self, panel, enabled):
        self.panel = panel
        self.enabled = enabled
        self.contacts = {}
        self.locked = False
        self.message = "Zwei Tasten 150 ms halten" if enabled else "Bedienung gesperrt"
        self.intent = None

    def stop(self, message):
        self.locked = True
        self.message = message
        self.intent = None

    def update(self, contacts, now_ms):
        """One complete frame of ID -> original key, including off-key contacts."""
        old = self.contacts
        self.contacts = dict(contacts)
        if self.intent and contacts.items() < old.items():
            elapsed = int(now_ms - self.since)
            if elapsed < OVERLAP_MS:
                self.stop(f"Zu kurz · {elapsed} von {OVERLAP_MS} ms")
            else:
                self.stop("Abgebrochen · bis zur Anzeige halten")
        if not contacts:
            if old and self.enabled and not self.locked:
                self.message = "Abgebrochen"
            self.locked = False
            self.intent = None
            return
        if self.locked or not self.enabled:
            return
        keys = set(contacts.values())
        if (len(contacts) > 2 or len(keys) != len(contacts) or "" in keys
                or any(contacts.get(i) != key for i, key in old.items())):
            self.stop("Abgebrochen · alle loslassen")
        elif len(contacts) == 1:
            self.message = "Zweite Taste drücken"
        else:
            candidate = resolve(self.panel, keys)
            if not candidate or (self.intent and candidate != self.intent):
                pending = next((name for name in keys if name in self.panel.plan.elements
                                and self.panel.state(name).pending is not None), None)
                self.stop(f"{pending} gesperrt · Auftrag offen" if pending
                          else "Ungültig oder gesperrt")
            elif self.intent is None:
                self.intent = candidate
                self.since = now_ms
                self.message = "Gemeinsam halten …"
            elif now_ms - self.since >= OVERLAP_MS:
                self.stop(candidate.description)
                return candidate
