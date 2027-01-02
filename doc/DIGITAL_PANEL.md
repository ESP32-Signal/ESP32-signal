# Digitales Stellpult – Phasen 1 und 2

Stand 02.01.2027 zu [Issue #1](https://github.com/ESP32-Signal/ESP32-signal/issues/1).
Das Modell lässt sich auf dem Entwicklungsrechner ohne Qt, GPIO oder serielle
Geräte ausführen. Im Projektverzeichnis mit Python 3.8+ (Standardbibliothek) starten.

```sh
python3 -B -m unittest discover -s test -p 'test_digital_panel.py'
make check
```

## Bestehende Anlage

- [PanelKeys und ControlPanel](../src/rail/panel.cpp) verarbeiten die
  [Tastenkombinationen](../docs/control-panel.md). Der [Beispielplan](../src/rail/panel_example.h)
  nutzt zwei 32er-Bänke und 20 ms Überlappung. Das digitale Pult soll später
  unabhängige Touch-IDs und zunächst 150 ms verwenden.
- CONTROL_PANEL (4) nimmt mit eigener Adresse am Tokenring und der
  Richtungsabstimmung teil. Ein Pult bedient ein Bahnhofsende, bis zu vier
  Pulte sind je Station möglich. DISPATCHER (3) bleibt separat.
  Bahnhof, RouteManager, DirectionManager und lokale Steuerungen entscheiden
  über Verschlüsse und Fahrtfreigaben. Das Pult zählt keine Achsen.
- [Teststrecke](../test/line_fixture.h) mit Strecke 9 und Adressen 1–5
  verbindet zwei Bahnhöfe über zwei Einfahrten und einen Blockposten.
  Sie enthält zwei Verschubbereiche und zwei Streckenblöcke.
  [GPIO.md](../GPIO.md) trennt Block/Einfahrt X2 (RX/TX/DE 25/26/27)
  und Bahnhof X8 (34/17/19). Das physische bench_panel hat deaktivierte
  UART-Pins. Diese Belegungen gelten nicht für den Pi.
- Bestehende Tests prüfen u. a. Rahmen, Bus, Abschnitte, Richtungswechsel,
  Fahrstraßen und physische Pultbedienung. Die neue Testsuite prüft nur
  die Grenze zwischen aufbereiteten Meldungen und Anzeigemodell.

## Anzeigeplan und lokale Schnittstelle

[example.json](../digital_panel/example.json) zeigt Bahnhof 10 mit drei
Gleisen, zwei Weichen, Ausfahrt S1 und Einfahrt S2, Verschubbereich V1,
fünf Zählstellen, Blöcken B2–B4 und Richtung R9. Die gegenüberliegende
Grenze ist AZ105. Quellen und IDs sind Beispielwerte für eine erweiterte
Topologie. Vor Betrieb mit der tatsächlichen Anlagenkonfiguration abgleichen.

[load_plan](../digital_panel/model.py) liest UTF-8-JSON, Version 1.
line, station und freshness_ms liegen bei 1–65535. Jedes Element hat
einen eindeutigen Namen, kind laut VALUES, eine positive ID und eine
Meldeadresse source (1–254). null kennzeichnet fehlende Überwachung wie
bei G1–G3. IDs gelten pro Art, block und shunt teilen einen Nummernraum.
Weichen verwenden 1–3, Signale 1–2, Gleise 1–255, Richtung die Strecken-ID.
next benennt Nachbarn in Zeichenreihenfolge. Jede Verbindung einmal
eintragen. Der Gleisgraph muss zusammenhängen. Die Richtung gehört zur
Strecke und hat keine Kanten. Kanten legen keine zulässigen Fahrwege fest.
Unbekannte Felder, doppelte Schlüssel und ungültige Verweise führen zu ValueError.

```python
from time import monotonic_ns
from digital_panel.model import Panel, load_plan

panel = Panel(load_plan("digital_panel/example.json"), lambda: monotonic_ns() // 1_000_000)
panel.update(3, "B2", "OCCUPIED", synced=True)
print(panel.state("B2"))
```

- Ein Ereignisloop ruft update für geordnete, geprüfte Einzelmeldungen auf.
  synced=True darf erst nach Synchronisierung des betreffenden Objekts
  gesetzt werden. Bei Verbindungsverlust oder neuer Bootkennung sofort
  disconnect(source) aufrufen und alte Eingaben verwerfen. Bei Ringverlust
  alle Quellen abmelden. state bei jeder Anzeigeaktualisierung abfragen.
  Ab freshness_ms gilt UNKNOWN. Unüberwachte Gleise bleiben unbekannt.
- actual folgt ausschließlich Rückmeldungen. request hält ein lokales Ziel
  und eine offene Nummer für Weichenlage, Signalhalt oder Richtung fest.
  finish beendet den passenden Auftrag bei Endergebnis oder Auftragsfrist.
  Der Aufrufer verwaltet diese Frist. Verlust entfernt offene Aufträge.
  operable beschreibt nur die lokale Verfügbarkeit eines Einzelobjekts.
  Für reale Bedienung fehlen unter anderem Sperrprüfung, Fahrstraßenbezug
  und aktuelle Busgeneration. Es gibt keinen Sende- oder Wiederholungspfad.

## Weitere Umsetzung

3. Qt Quick zeigt Bahnhof und Strecke zusammen, unterscheidet unbekannt,
   Störung, Ist und Soll. Speicher und Latenz früh messen.
4. Start/Ziel und Gruppenaktionen an gültige Kombinationen binden,
   nach einmaliger Auslösung alle Kontakte abwarten. Maus nur im Entwicklungsmodus.
5. Simulation speist dieselbe Schnittstelle mit Zugbewegungen und Fehlern.
6. USB und UART mit konfigurierbarem Gerätepfad und Richtungssteuerung
   an [Protokoll v3](../docs/rs485-protocol.md) anbinden. Vorzugsweise
   Frame-Decoder, BusManager und [Panel-Codec](../src/rail/panel_frame.h)
   wiederverwenden. CRC, Token, Sequenz, Bootkennung und Empfängerbezug prüfen.
   Snapshot 25 liefert Stationszustand und Ergebnis. Für einzelne Blöcke
   Eigentümermeldungen 7 und für Zählstellen Typ 5/7 auswerten. Fehlende
   Nachweise bleiben unbekannt. Lokale Nummern auf gültige Antragsnummern,
   Station, Bootkennung und Snapshot-Ticket abbilden. Weichenauftrag 21 ist
   ein Umschalten. Vor Versand bestätigte Ausgangslage erneut prüfen.
7. Element- und Busdiagnose, begrenztes SQLite-Protokoll und CSV ergänzen.
8. Pi Zero 2 W mit Waveshare RS485 CAN HAT (CAN ungenutzt) prüfen.
   GPIO4 ist unbestätigt. Pinout, DE/RE-Polarität, Terminierung, Isolation,
   Massepotentiale, Störungen und Bootverhalten anhand Herstellerunterlagen
   und Hardware prüfen. UART-Konsole deaktivieren, PL011 prüfen.
   systemd-Kiosk ohne Root mit EGLFS/KMS oder Wayland erproben.
9. Bedienung und Installation dokumentieren und Abnahme nachführen.

## Abnahmekriterien in Issue-Reihenfolge

| Kriterium | Ergebnis am 02.01.2027 |
| --- | --- |
| 1 Desktop-Simulation | Modell ohne Buszugriff getestet. Simulation, Fenster und Vollbild offen. |
| 2 USB und HAT | Offen, keine Gerätetreiber oder Transportauswahl. |
| 3 Gesamtbild | Plan und unbekannte Gleise getestet. Darstellung offen. |
| 4 Mehrfingerbedienung | Offen einschließlich Abbruch, Dauerkontakt und Fehlkombinationen. |
| 5 Protokoll und Wiederanlauf | Bestehende frame/bus-Tests bestanden. Modell prüft Timeout, Verlust, Neusynchronisierung und Verwerfen offener Aufträge. Digitale Telegramme und Wiederholungsverhalten am Bus offen. |
| 6 Zustandsanzeige | Gleichzeitige Belegungen, Weichenlagen, Fehler und Richtungsantrag im Modell geprüft. Vollständiger Wechsel und sichtbare Anzeige offen. |
| 7 Physisches Pult | Unverändert. Native panel-Suite und PlatformIO-Build bench_panel bestanden. Gemeinsamer Hardwarebetrieb offen. |
| 8 Pi | Full HD, USB-Multitouch, UART-Timing, Störfestigkeit, RAM unter 350 MiB, lokale Rückmeldung unter 100 ms und 24 h ohne Swap-Abhängigkeit offen. |
| 9 Dokumentation | Modell, Konfiguration und Tests beschrieben. Installation und Bedienung der späteren Anwendung offen. |

`make -B -j4 check` bestand mit neun C++-Suiten und fünf Python-Tests
(Python 3.12.3). `pio run -e bench_panel` bestand. Keine Hardware geflasht
oder geprüft. Softwaretests ersetzen keine Sicherheitsabnahme.
