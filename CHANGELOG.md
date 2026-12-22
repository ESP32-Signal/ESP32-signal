# Änderungen

## RS-485 als einzige Firmware

- Alte Funkfirmware, Kabelpaarung, Weichen-Weboberfläche und OLED-Treiber entfernt.
- Die serielle Diagnose bleibt im Standardziel rail verfügbar.

## Gleisbildstellpult

- CONTROL_PANEL mit Zweitastenbedienung, Gruppenfunktionen und lokaler LED-Ausleuchtung.
- Konfiguration v6, Adressfreigabe, korrelierte Ergebnisse und vollständige Zustandsmeldungen.
- Sieben-Knoten-Test und ESP32-Ziel bench_panel für simulierte Baugruppen.

## Phase 6 – Fahrstraßenverwaltung

- Zug- und Verschubfahrstraßen mit Stellpultanträgen, Weichenverriegelung und Statusmeldungen.
- Rückstellung nach Achspassage, Zielgleisanzeige bei Einfahrt und manuelle Auflösung.
- RouteStore für gespeicherte Sperren und Neustarttests in der Simulation.

## Phase 5 – Streckenerlaubnis

- Richtungswechsel mit Räumung, Einzelbestätigungen und Versionsprüfung.
- Busprotokoll v3 mit erweitertem Richtungsstatus. Alle Teilnehmer gemeinsam aktualisieren.
- Simulation mit fünf Anlagenmodulen und optionalem Pult in make check.

## Phase 4 – Abschnittsverwaltung

- Eigentümer, Zählbilanz, Weichenfreimeldung und kontrollierte Grundstellung
  ergänzt. Negative Bilanzen bleiben als Fehler erhalten.
- Gegenseitige Bestätigung der Zählhistorie über RS-485 eingeführt.
  Konfiguration v4 und Protokoll v2 erfordern eine gemeinsame Umstellung.
- Fünfknoten-Simulation mit Verschub, Zugfahrt und Ausfalltests ergänzt.

## Phase 3 – RS-485

- Versionierten Rahmen, CRC-16, Tokenübergabe und Teilnehmerüberwachung ergänzt.
- Pultbefehle, Empfängerbezug und Ablaufzeiten für Signalbefehle umgesetzt.
- Konfiguration auf Version 3 angehoben. ESP32-Busprüfprogramm und native
  Vierknoten-Simulation mit Fehlerfällen hinzugefügt.

## Phase 2 – Lokale Steuerungen

- X2- und X8-Prüfstandprofile, Relais, MAX7219, Achszähler, digitale
  Freimeldung, Weichensteuerung und Signalbegriffe umgesetzt.
- Fahrdienstleiterpult als eigene Rolle mit Antragsmodell ergänzt.
  Konfiguration auf Version 2 angehoben. OLED und lokale Bedientasten
  entfallen in der neuen Firmware.
- Native Tests für lokale Steuerungen und GPIO-Treiber ergänzt.

## Phase 1 – Projektgrundlage

- Gemeinsames PlatformIO-Ziel rail als Standard hinzugefügt.
- Zustände, versionierte lokale Konfiguration, Startprüfung und abstrakte
  Hardwarezugriffe eingeführt.
- Native Simulation, Regressionstests und deutsche Architekturunterlagen
  ergänzt. Betriebsfunktionen folgen ab Phase 2.
