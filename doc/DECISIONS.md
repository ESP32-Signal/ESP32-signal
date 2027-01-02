# Projektentscheidungen

## 2027-01-02 – GitHub als gemeinsamer Projektstand

Aufträge und Abnahmekriterien stehen in GitHub Issues. Änderungen und Prüfergebnisse werden über verknüpfte Pull Requests nachvollziehbar. Siehe [Arbeitsablauf](WORKFLOW.md).

## Weitere Einträge

Je Entscheidung Datum, Ausgangslage, betroffene Komponenten, gewählte Lösung, Auswirkungen, offene Prüfungen und Verweis auf Issue oder Pull Request angeben. Unbestätigte Annahmen ausdrücklich kennzeichnen.

## 2027-01-02 – Digitales Stellpult, Phasen 1 und 2

Für [Issue #1](https://github.com/ESP32-Signal/ESP32-signal/issues/1) nutzen
Desktop und Pi ein transportunabhängiges Python-Modell mit einem eigenen
JSON-Anzeigeplan. So lassen sich Rückmeldungen und Ausfälle vor der Auswahl
des Qt-Backends ohne Hardware prüfen. Das Anzeigeformat ändert weder die
Modulkonfiguration v7 noch das Busprotokoll v3. Die Anlagenmodule behalten
alle Freigaben. Die Zuordnung zu realen Meldungsquellen, Pi-Ressourcen und
HAT-Eigenschaften bleiben zu prüfen. Siehe [Schnittstellen und Tests](DIGITAL_PANEL.md).

## 2027-01-02 – Qt-Quick-Anzeige für Phase 3

Für [Issue #1](https://github.com/ESP32-Signal/ESP32-signal/issues/1) ergänzt
ein optionales layout den Anzeigeplan. Die GUI benötigt Positionen für jedes
Element, damit Bahnhof und Strecke gemeinsam sichtbar bleiben. Bestehende
Modellpläne ohne Positionen bleiben lesbar. PySide6-Essentials wird nur
für die Anzeige und den separaten GUI-Test benötigt. Der statische
Vorschaumodus bleibt vom normalen Start getrennt. Messungen auf dem Pi
und die Prüfung eigener Layouts stehen aus. Siehe [Phase 3](DIGITAL_PANEL.md#phase-3).

## 2027-01-02 – Zweitastenbedienung im digitalen Stellpult

Für [Issue #1](https://github.com/ESP32-Signal/ESP32-signal/issues/1) erfasst
Qt die Kontakt-IDs am Fenster. Die lokale Gestenerkennung verwendet eine
monotone Uhr unabhängig von der angehaltenen Vorschauzeit. Zwei Kontakte
müssen mindestens 150 ms auf denselben Tasten bleiben. Nach Auslösung oder
ungültiger Kombination müssen alle Kontakte enden. Der Mausersatz benötigt
`--dev-mouse`. Die [Phase 4](DIGITAL_PANEL.md#phase-4) liefert lokale
Bedienwünsche. Zuordnung zum Bus und Prüfung mit USB-Touch bleiben offen.

## 2027-01-02 – Lokale Übungsanlage für Phase 5

Für [Issue #1](https://github.com/ESP32-Signal/ESP32-signal/issues/1) erhält
das digitale Stellpult einen eigenen Simulationsmodus. Das Szenario liefert
zeitgesteuerte Rückmeldungen an das bestehende Modell. Die statische Vorschau
bleibt verfügbar. Nach Unterbrechung einer laufenden Aktion bleiben die
Signale auf Halt und die Übung gesperrt. Ein expliziter Szenarieneustart
verwirft den Übungszustand. Reale Stationslogik, Protokollintegration und
Hardwareprüfung bleiben separat. Siehe [Phase 5](DIGITAL_PANEL.md#phase-5).
