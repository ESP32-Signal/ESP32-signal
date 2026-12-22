# Architektur und Ausgangszustand

Vor Beginn war der Arbeitsbaum bei 9d123cb sauber. PlatformIO baut Arduino für
esp32dev mit den Rollen block und bahnhof. main.cpp verbindet ESP-NOW,
Paarung per Kabel, OLED, Achssensor und Bahnhofsbedienung mit Webkonfiguration.
GPIO.md beschreibt X2 und X8, zwei verkettete Matrizen am Bahnhof und vier
Weichen. Vier eigenständige C++-Tests prüfen Achsen, Bahnhof, Matrix und
Protokoll. Die [alte Beschreibung](legacy.md) gilt nur für diese Firmware.

Die neue gemeinsame Firmware liegt unter src/rail. Getrennte Quellfilter
verhindern, dass alte Pinbelegungen, Rückblock-Nullstellung oder Funklogik
aktiv werden. Die bisherige Entprellung mit unsigned Zeitdifferenzen und die
Ziffernmuster aus matrix.cpp dienen als Vorlage für Phase 2.

## Phase 1

types.h definiert Zustände und Zeitvergleich. rail_config.h und config.cpp
prüfen die lokale Konfiguration unabhängig von Arduino. hardware.h trennt
logische Ein- und Ausgaben von Treibern. Nur der native Test bindet
test/simulation.h ein. Ein Neustart beginnt mit Halt, unbekannten Abschnitten,
ungültiger Zählhistorie und gesperrten Bewegungen.

```mermaid
stateDiagram-v2
  [*] --> Laden
  Laden --> Gesperrt: Speicher fehlt
  Laden --> Validieren: Datensatz vorhanden
  Validieren --> Gesperrt: Fehler
  Validieren --> Gesperrt: Phase 1 ohne Betriebslogik
```

## Zielbild ab Phase 2

Je Bahnhofsende übernimmt ein Stationsmodul die Ausfahrt und Weichen.
Ein eigenes Einfahrmodul begrenzt den lokalen Verschubbereich zur Strecke.
Zwischen zwei Einfahrmodulen liegen null oder mehrere Blockposten.
Alle Module teilen einen Bus. Ein späterer Nachrichtenverteiler trennt
Senderecht, Abschnittsmeldungen und betriebliche Erlaubnis. Die Bedienung
nutzt dieselben geprüften Befehle wie die spätere serielle Diagnose.
