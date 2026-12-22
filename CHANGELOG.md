# Änderungen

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

- Gemeinsames PlatformIO-Ziel rail als Standard hinzugefügt. Die bisherigen
  Ziele block und bahnhof bleiben separat baubar.
- Zustände, versionierte lokale Konfiguration, Startprüfung und abstrakte
  Hardwarezugriffe eingeführt.
- Native Simulation, Regressionstests und deutsche Architekturunterlagen
  ergänzt. Betriebsfunktionen folgen ab Phase 2.
