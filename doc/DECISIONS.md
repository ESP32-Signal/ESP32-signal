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
