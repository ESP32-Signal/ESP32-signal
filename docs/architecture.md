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

## Phase 2 · lokale Steuerungen

Die Prüfstandziele verwenden bench.cpp. Sie arbeiten unabhängig vom
betrieblichen Startpfad. Sie laden ausschließlich die festen Teilprofile
für den lokalen Test. Die weiteren Steuerungen sind als C++-Komponenten
mit zyklischem poll-Aufruf implementiert. Die Anbindung an echte
Freigabedaten folgt mit Bus, Abschnittsverwaltung und Fahrstraßen.

BlockSignals verlangt aktuelle Richtung, aktuelle Freimeldung und einen
unbeanspruchten Abschnitt. Bei widersprüchlichen Richtungen bleiben beide
Relais aus. Zwischen Abschalten und Einschalten liegt eine konfigurierbare
Sperrzeit. Null sperrt jede Freigabe. MainSignal nimmt bei Ablauf der
Freigabe Gelb vor Grün zurück und löscht die Anzeige. Eine fehlgeschlagene
Ausgabe sperrt die Steuerung. Der Treiber kennt keine Relaisrückmeldung.

Bei Verschub bleibt Rot an. Ab Beginn der Freigabe wechselt die Matrix
alle 1000 ms zwischen Gleis und Kreuzen. Die Bildtransformation spiegelt
zuerst horizontal und dreht danach im Uhrzeigersinn.

```mermaid
stateDiagram-v2
  [*] --> UNKNOWN
  UNKNOWN --> STRAIGHT: Gerade bestätigt
  UNKNOWN --> DIVERGING: Abzweig bestätigt
  STRAIGHT --> MOVING: geprüfter Stellauftrag
  DIVERGING --> MOVING: geprüfter Stellauftrag
  MOVING --> STRAIGHT: Ziel erreicht
  MOVING --> DIVERGING: Ziel erreicht
  MOVING --> FAULT: Timeout oder Sperre
  STRAIGHT --> FAULT: Endlage verloren
  DIVERGING --> FAULT: Endlage verloren
```

Der Aufrufer muss Endlagen und Freimeldung zyklisch prüfen. Erwartete
Belegung bei stehender Weiche verändert die Endlage nicht. Eine Störung
bleibt gespeichert. Die spätere Fahrstraßenverwaltung ist für die
Verriegelung und Rücknahme aller betroffenen Freigaben verantwortlich.

## Fahrdienstleiter

DISPATCHER ist ein eigener Busteilnehmer ohne lokale Anlagensteuerung.
dispatcher.h erzeugt Anträge für ein zugeordnetes Bahnhofsende. Das
Bahnhofsmodul bleibt für die betriebliche Prüfung und Ausführung zuständig.
Der Ausfall des Pults darf keine Verriegelung lösen.

## Phase 3 · Bus

FrameDecoder prüft den Bytestrom. BusManager übernimmt Senderecht,
Wiederanlauf, Überwachung und Zustellung an genau einen Empfangsplatz.
messages.cpp trennt die Nachrichtenprüfung von Fahrstraßen und Signalen.
BusPort fasst einen vollständigen Sendeauftrag zusammen, damit der
UART-Treiber DE bis zum letzten Stopbit steuern kann. Der frühere
byteweise Rs485Driver verbleibt im einfachen Testmodell der Phase 1.

EspBusPort verwendet UART2. Das getrennte Ziel bench_bus dient der
Leitungsprüfung. Es wertet keine Fahrbefehle aus. Das Standardziel bleibt
ohne vollständige Konfiguration und betriebliche Integration gesperrt.

## Phase 4 · Abschnittsverwaltung

SectionManager verwaltet höchstens zwei Achszählabschnitte und drei lokale
Weichenfreimeldungen. begin prüft die Modulkonfiguration. Für BusManager
und AxleCounter ist dieselbe Neustartkennung erforderlich. Die Anwendung
übergibt in jedem Zyklus den aktuellen AxleSnapshot an SectionManager::poll.
Dieser Aufruf bedient den Bus, prüft dessen Generation und verarbeitet die
Grenzmeldungen. Andere Nachrichtentypen gibt er an die Anwendung zurück.
Die Abschnittsmeldung wird erst beim tatsächlichen Senden erstellt.

view liefert Zustand, Bilanz und Fehlercode für eine Abschnitts-ID.
Die Entscheidungslogik steht in sections.cpp, das Drahtformat in
section_frame.cpp. Der Standardstart bleibt bis zur vollständigen
Gerätekonfiguration gesperrt. Die Integration läuft im nativen Test.

## Phase 5 · Streckenerlaubnis

[DirectionManager](direction-management.md) verwendet SectionManager und
BusManager im selben Pollzyklus. Das konfigurierte Ende A koordiniert
Versionswechsel. Die Fahrtentscheidung und die Verwaltung bestehender
Streckenansprüche gehören zur Fahrstraßenlogik in Phase 6.

## Phase 6 · Fahrstraßen

Der [RouteManager](route-management.md) verbindet Pult, Richtung,
Abschnittsdaten, Weichen und die beiden lokalen Signale des X8.
Er meldet den Streckenanspruch an DirectionManager. RouteStore trennt
die Sicherung der Verriegelung vom Lebenszyklus einer Freigabe.

## Physisches Gleisbildstellpult

[CONTROL_PANEL](control-panel.md) ergänzt die Pultrolle DISPATCHER.
PanelIO kapselt die Erweiterungsbaugruppen. Der Bahnhof prüft alle
Anträge und liefert Zustände für die lokale Ausleuchtung. Die
Sieben-Knoten-Simulation verwendet dieselbe Bedienlogik wie bench_panel.
