# Lokale Achszählung und Abschnittsbilanz

Pro Zählstelle werden beide Kontakte unabhängig entprellt. Für überlappende
Kontakte gilt folgende Folge. Rückwärts durchlaufene Schritte
nehmen den Fortschritt zurück. Ein Rückzug auf die Ausgangsseite zählt nicht.

```mermaid
stateDiagram-v2
  Frei --> A
  A --> Beide
  Beide --> B
  B --> Frei: Passage oder Rückzug
  Frei --> B
  B --> Beide
  Beide --> A
  A --> Frei: vollständige Gegenfahrt oder Rückzug
```

AxleCounter speichert die Eintrittsseite. Nach Überlappung zählt nur das
Verlassen über die Gegenseite, unabhängig von Signal und Fahrtrichtung.
Der erste Rohimpuls setzt partial bis zur stabilen Ruhe. Ein einzelner
entprellter Kontakt ohne Überlappung ist mehrdeutig und sperrt die Zählstelle.
Beim Start müssen beide Kontakte für die Entprellzeit frei sein.
valid beschreibt ausschließlich die lokale Erfassung seit diesem Start.
Es bestätigt keine vollständige Abschnittshistorie. Ungültige Sprünge und Zeitüberschreitungen sperren
die Auswertung. Die Kontaktüberlappung ist noch zu messen.

## Abschnittsverwaltung ab Phase 4

Jeder Streckenblock und Verschubbereich hat genau einen Eigentümer an
einer seiner beiden Grenzen. Er führt eine vorzeichenbehaftete Bilanz.
Die Einfahrtrichtung ist pro Grenze konfiguriert. Für ein Bahnhofsende
gelten die folgenden Änderungen pro vollständiger Achse.

| Passage | Verschubbereich | Erster Streckenblock |
| --- | ---: | ---: |
| AZ1 zur Strecke | +1 | 0 |
| AZ1 zum Bahnhof | −1 | 0 |
| AZ2 zur Strecke | −1 | +1 |
| AZ2 zum Bahnhof | +1 | −1 |

Der Eigentümer übernimmt die Differenzen der kumulativen Richtungswerte.
Die Ereignisnummer muss zur Summe modulo 2³² passen. Mehrere Achsen in
derselben Richtung zwischen zwei Meldungen sind zulässig. Wenn beide
Zähler in einem Intervall steigen, lässt sich eine zwischenzeitlich negative
Bilanz nicht ausschließen. Der Abschnitt wechselt dann vorsorglich auf FAULT.
Rückläufige Zähler, Überlauf der Bilanz und widersprüchliche Zuordnungen
sperren ebenfalls. Ein negativer Stand bleibt für die Diagnose erhalten.

```mermaid
stateDiagram-v2
  [*] --> UNKNOWN
  UNKNOWN --> Pruefung: örtlich geprüft und protokolliert
  Pruefung --> FREE: beide Grenzen bestätigt und Bilanz null
  Pruefung --> OCCUPIED: gültige positive Bilanz
  FREE --> Pruefung: lokale Änderung oder Passage
  OCCUPIED --> Pruefung: lokale Änderung oder Passage
  FREE --> OCCUPIED: bestätigte Einfahrt
  OCCUPIED --> FREE: bestätigte letzte Ausfahrt
  Pruefung --> FAULT: Zählfehler
  FREE --> FAULT: unplausible Ausfahrt
  OCCUPIED --> FAULT: Zählfehler
  FREE --> UNKNOWN: Historie unterbrochen
  OCCUPIED --> UNKNOWN: Historie unterbrochen
  FAULT --> Pruefung: Ursache behoben und geprüfte Grundstellung
```

Pruefung bezeichnet eine interne Wartebedingung. Nach außen gilt UNKNOWN.
Bei einer Teilpassage oder geänderten lokalen Ereignisnummer ist eine
aktuelle Bestätigung der anderen Grenze nötig. Die Gegenseite übernimmt
eine Freimeldung nur mit eigener Neustartkennung, Ereignisnummer und
Historiennummer. Eine Meldung über den zweiten Abschnitt derselben
Zählstelle kann eine Freimeldung sperren, aber ihr Alter nicht erneuern.

### Grundstellung und Störung

Nach dem Einschalten ist keine Bilanz gültig. Bei Neustart, Ausfall,
Busfehler oder zu alten Daten wird die Zählhistorie verworfen. Erkennt
nur die Gegenseite eine Unterbrechung, erhöht sie ihre Historiennummer.
Der Eigentümer muss bei deren Änderung seine Grundstellung verwerfen.

```mermaid
sequenceDiagram
  participant G as Gegenseite
  participant E as Eigentümer
  participant L as Protokoll
  G->>E: Zählstand mit neuer Historiennummer
  E->>G: UNKNOWN
  Note over E: Örtliche Leerprüfung und bewusster Auftrag
  E->>L: Bediener, Zeit, Abschnitt, alte Bilanz und beide Zählstände
  L-->>E: Speicherung bestätigt
  G->>E: Erneute gültige Grenzmeldung
  E->>G: Zustand mit Historiennummer und berücksichtigtem Ereignis
```

resetAfterInspection setzt ausschließlich die Abschnittsbilanz zurück.
Die kumulativen Zähler laufen weiter. Nur der Eigentümer darf bei ungültiger
Historie, ruhenden gültigen Grenzen, Bediener-ID und bestätigter örtlicher
Leerprüfung eine Grundstellung durchführen. Bei fehlgeschlagenem Logeintrag
bleibt der Zustand unverändert. Ein Zuordnungsfehler erfordert einen
Neustart mit korrigierter Konfiguration. ResetLog ist eine Schnittstelle.
Im Test schreibt sie ins RAM. Eine dauerhafte Ablage und Bedienoberfläche
für reale Grundstellungen stehen aus.

Weichenabschnitte verwenden samplePoint mit dem jeweiligen Freimelder.
Fehlende oder veraltete Messwerte ergeben UNKNOWN. Die Achsbilanz gilt
ausschließlich für Strecken- und Verschubabschnitte.

### Grenzen

Die Übertragung benötigt Zeit. Neue Bewegungen an einer entfernten Grenze
sind erst nach einer Meldung bekannt. Treffen Ausfahrten vor den zugehörigen
Einfahrten ein, kann der Abschnitt vorsorglich in FAULT gehen. Abtastzeit,
Busumlauf, Abschnittslänge und Geschwindigkeiten sind am Prüfstand gemeinsam
zu überprüfen. Ein freier Abschnitt allein stellt kein Signal auf Fahrt.

## Diagnose am Prüfstand

Bei `bench_x2` ist A GPIO32 und B GPIO33. `bench_x8` liest ausschließlich
AZ1 an GPIO35/36 ein. AZ2 liegt am Einfahrmodul `bench_entry_x2` auf
GPIO32/33 und wird über RS485 gemeldet. Der lokale X8-Prüfstand hat
keinen Busbetrieb. Alle Kontakte sind aktiv HIGH.
In Ruhe muss `gpio` zweimal 0 zeigen. `axle` zeigt mit A und B die
kumulierten Achsen je Fahrtrichtung. In der Zeile `event=contacts` steht
`active` für die aktuell betätigten Kontakte und `activeAtFault` für
den Zustand beim ersten Fehler.

### Fehlercodes des Achszählers

Der Wert `fault` in `event=axle` entspricht dem Namen `faultName` in
`event=contacts`. Die Bitpaare in den Beispielen zeigen die entprellten
Kontaktzustände in der Reihenfolge (A,B).

| `fault` | `faultName` | Bedeutung und Auslöser |
| --- | --- | --- |
| 0 | `NONE` | Kein Fehler erkannt. Während der Startprüfung kann noch `valid=0` gelten, während einer Passage `partial=1`. |
| 1 | `INVALID_INPUT` | Mindestens ein Eingang liefert weder `ACTIVE` noch `INACTIVE`. |
| 2 | `START_OCCUPIED` | Mindestens ein Kontakt ist beim ersten Abtasten oder vor Abschluss der Startprüfung aktiv. |
| 3 | `SEQUENCE` | Beide entprellten Kontakte wechseln im selben Abtastschritt, etwa `00 → 11` oder `10 → 01`. |
| 4 | `TIMEOUT` | Seit dem ersten aktiven Rohsignal ist die Zeitgrenze erreicht, bevor beide Kontakte wieder stabil frei waren. Am Prüfstand beträgt die Grenze 2000 ms. |
| 5 | `CONFIG` | Die Boot-ID oder die Entprellzeit ist null oder die Zeitgrenze für die Passage ist kleiner oder gleich der Entprellzeit. |
| 6 | `INCOMPLETE` | Beide Kontakte sind wieder frei, ohne dass zuvor beide gleichzeitig aktiv erkannt wurden, etwa `00 → 10 → 00` oder `00 → 01 → 00`. |

Bei `fault=6` ist `activeAtFault=none` daher typisch. Der Zähler erkennt
die fehlende Überlappung erst beim Freiwerden. Prüfen, ob beide
Lichtschranken während der Passage lange genug gleichzeitig HIGH liefern,
damit der Zähler den Zustand `11` nach der Entprellung erkennt.

Der erste Fehler bleibt bis zur Neuinitialisierung gespeichert. Der Zähler
setzt `valid=0 partial=1` und stellt die Zählung ein. Auch bei freien
Kontakten bleibt dann `partial=1` gesetzt. Der Befehl `axle` liest den
Zustand nur aus.

### Funktionstest

Nach Behebung der Ursache und Prüfung des freien Bereichs beide Kontakte
freihalten und den Prüfstand neu starten.
Vor dem Test `valid=1 fault=0` abwarten. Für eine Achse Richtung B die
GPIO-Pegel (A,B) von 00 über 10, 11 und 01 zurück auf 00 schalten.
Jeden Schritt länger als 5 ms halten und die Passage in weniger als
2000 ms abschließen. Für Richtung A die Reihenfolge umkehren.
