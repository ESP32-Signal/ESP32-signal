# Digitales Stellpult – Phasen 1 bis 5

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

3. Umgesetzt in [Phase 3](#phase-3). Qt Quick zeigt Bahnhof und Strecke zusammen, unterscheidet unbekannt,
   Störung, Ist und Soll. Speicher und Latenz früh messen.
4. [Phase 4](#phase-4) prüft Start/Ziel und Gruppenaktionen.
   Nach einmaliger Auslösung alle Kontakte abwarten. Maus nur im Entwicklungsmodus.
5. Die [Simulation](#phase-5) speist dieselbe Schnittstelle mit Zugbewegungen und Fehlern.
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

## Zwischenstand nach Phase 2 – Abnahmekriterien in Issue-Reihenfolge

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

## Phase 3

Die Qt-Quick-Anzeige benötigt PySide6-Essentials. Auf Linux x86-64 mit
Python 3.12.3 und PySide6-Essentials 6.12.1 getestet. Im Projektverzeichnis
eine virtuelle Umgebung anlegen und aktivieren.

```sh
python3 -m venv ~/.venvs/stellpult
source ~/.venvs/stellpult/bin/activate
python3 -m pip install PySide6-Essentials
python3 -m digital_panel.gui --preview
python3 -m digital_panel.gui --plan digital_panel/example.json --fullscreen
make check-gui
```

F11 wechselt zwischen Fenster und Vollbild. Escape schließt die Anzeige.
Ein Element anklicken oder antippen, um unten Quelle, Ist, Soll und offenen
Auftrag zu lesen. Die Auswahl erzeugt keinen Bedienauftrag. Die Anzeige
öffnet keine Geräte. Ohne Datenquelle bleiben überwachte Elemente unbekannt.
Die Vorschau verwendet ein festes Testbild mit angehaltener Modellzeit und
ist nur mit dem mitgelieferten Beispiel verfügbar.

### Spurplan zeichnen

Das optionale JSON-Feld layout ist für die GUI erforderlich. Jedem Namen
genau ein Paar [x, y] in ganzzahligen Zeichenkoordinaten zuordnen.
Der Ursprung liegt links oben im Gleisfeld. Zulässig sind x von 65 bis
1240 und y von 75 bis 305. Doppelte Positionen sind ungültig. Die Ansicht
skaliert das gesamte 1280 × 720 große Bild proportional. Abstände und
Lesbarkeit eigener Pläne visuell prüfen. Die Validierung erkennt keine
Überlappungen von Texten. Schwarze Gleisbänder zeigen die Topologie.
Die Symbole zeigen die Rückmeldungen. Ein Strich steht für fehlende
Überwachung, ein Fragezeichen für unbekannte Werte. Die Weichensymbole
zeigen Gerade oder Abzweig unabhängig von der gezeichneten Orientierung.

### Tischfelder nach dem Vorbild SpDrS60

Der Beispielplan verteilt die Elemente auf 16 Spalten und fünf Reihen
mit je 80 × 76 Zeicheneinheiten. Die Mittelpunkte liegen bei
x = 40 + 80 × Spalte und y = 38 + 76 × Reihe, jeweils ab Index 0.
Die letzte Spalte enthält die Zählstelle AZ105.
Bestehende Pläne behalten ihre Koordinaten. Eigene Pläne auf das Raster
ausrichten und Platz für die Übungssteuerung lassen.

Bei Signalen bestimmt `facing` die Fahrtrichtung. `right` setzt den
Signalgeber unter das horizontale Gleis, `left` darüber. Der kurze Mast mit
Querfuß liegt auf der dem Signalkopf gegenüberliegenden Seite. Ohne Angabe gilt für Signal-ID 1 rechts und für ID 2
links. Die Taste umfasst das gesamte Element einschließlich Signalgeber.
Bei der Einfahrt zeigt S2 nach links. S1 bleibt als Ausfahrsignal auf Halt
und zeigt nach rechts. Beide Signalgeber lassen das Gleisband sichtbar.

Die helle Richtungstaste R9 liegt unten rechts im Streckenfeld zwischen
B4 und AZ105. Das ganze Feld ist für RWT + R9 und S1 + R9 bedienbar.
Bei bestätigtem A → B leuchtet das obere rechte Dreieck gelb, bei B → A
das untere linke. Ansonsten bleiben beide dunkel. Das kleine Fenster
zeigt N für neutral, R mit Richtung für Räumen, ↔ für Wechsel, ! für
Störung oder ? für unbekannt. Der runde Melder leuchtet bei laufendem
Wechsel gelb und bei Störung rot.

Gelbe Leuchtfelder markieren den Fahrweg, rote die Belegung. Ein weißes
Abschnittsfeld zeigt eine bestätigte Freimeldung. Das Beispiel orientiert
sich am Foto eines SpDrS60. Die Farben und Symbole sind für diese Übung
vereinfacht. Raster, Signalpositionen, Pfeilrichtung und Bedienflächen
sind in den Modell- und GUI-Tests geprüft.

[Display](../digital_panel/gui.py) liest das Modell alle 100 ms im
GUI-Thread und aktualisiert die Ansicht bei Änderungen. Dadurch kann eine
abgelaufene Meldung bis zum nächsten Durchlauf sichtbar bleiben. Die
Offline-Kennung gilt für diese Phase ohne Transport. Die Vorschau ist
keine betriebliche Anzeige.

### Prüfstand Phase 3

- Kriterium 1 teilweise erfüllt. Fenster, Vollbildwechsel und statische
  Offline-Anzeige getestet. Bewegte Simulation folgt in Phase 5.
- Kriterium 3 am Beispiel geprüft. Bahnhof und gesamte Strecke gleichzeitig
  sichtbar. Unüberwachte Gleise, fehlende Meldungen und Ablauf einer
  Freimeldung geprüft. Kein realer Bus angeschlossen.
- Kriterium 6 teilweise erfüllt. Vorschau mit zwei belegten Blöcken,
  beiden Weichenlagen, offenem Sollwert, Teilpassage, Zählstörung und
  Räumrichtung visuell geprüft. Dynamische Abläufe bleiben offen.
- Kriterium 8 offen. Full-HD-Einzelbild mit Qt offscreen und Software-Backend
  auf x86-64 erzeugt. Maximaler RSS laut GNU time inklusive Bildschirmkopie
  92 120 KiB. Keine Aussage über Pi, Eingabelatenz oder Dauerbetrieb.
- Kriterium 9 für den GUI-Teil ergänzt. Kriterien 2, 4, 5 und 7 behalten
  den Stand aus Phase 2. Die Firmware wurde nicht verändert.

`make check` bestand mit neun C++-Suiten und sechs Python-Tests.
`make check-gui` bestand mit zwei Offscreen-Tests für Vorschau,
Diagnoseauswahl, F11 und zeitabhängige Rückmeldungen. Keine Prüfung
an einem physischen Display oder Touchscreen.

## Phase 4

Die Vorschau erkennt lokale Bedienwünsche. Das Signal `PanelView.recognized`
liefert einmalig ein `Intent` mit Aktion, Objekt-ID und Beschreibung.
Die Anzeige „Erkannt“ bestätigt nur die Geste. Es gibt keine Übertragung,
Fahrtfreigabe, Änderung der Istwerte oder Bestätigung durch den Bahnhof.
Ohne `--preview` oder `--simulate` ist die Bedienung mangels Synchronisierung gesperrt.

### Ausprobieren

In der [Python-Umgebung aus Phase 3](#phase-3) starten.

```sh
python3 -m digital_panel.gui --preview
python3 -m digital_panel.gui --preview --dev-mouse
```

Auf dem Touchscreen S2 und G1 in beliebiger Reihenfolge berühren.
Beide mindestens 150 ms gleichzeitig halten. Die Anzeige meldet
beim ersten Versuch „Erkannt #1 · Fahrstraße 1 · S2 → G1“. Die beiden
Tasten bleiben violett umrandet. Der Zähler steigt mit jeder erkannten
Kombination. Die statische Vorschau verändert weder Signal noch Weichenlage. Erst nach vollständigem Loslassen
eine neue Kombination beginnen. Für die Weichenprobe WGT und W2 verwenden.

Im ausdrücklich aktivierten Entwicklungsmodus die linke Maustaste auf S2
gedrückt halten, den Zeiger auf G1 bewegen und zusätzlich die rechte Taste
halten. Jede Taste bleibt ihrem Druckort zugeordnet. Im Normalmodus dient die Maus ausschließlich zur Diagnose.
Bei „Zu kurz“ zeigt die Anzeige die gemessene gemeinsame Haltezeit an.
Beide Tasten bis zur violetten Bestätigung gedrückt halten.

| Tasten | Lokaler Bedienwunsch |
| --- | --- |
| Signal und konfiguriertes Ziel | Fahrstraße |
| WGT und Weiche | Weiche umstellen |
| WSpT oder WESpT und Weiche | Manuelle Sperre setzen oder aufheben |
| HaGT und Signal | Halt anfordern |
| FRT und Startsignal | Fahrstraße des Starts zurücknehmen |
| RWT und Richtung | Richtungswechsel anfordern |

Im Beispiel hat W1 einen offenen Auftrag. R9 zeigt eine Räumrichtung.
Beide sind deshalb für neue Aufträge gesperrt. Die Gleise G1–G3 dienen
als Zieltasten ohne Freinachweis. Die optionale JSON-Liste `routes`
verknüpft eine eindeutige ID (1–65535) mit `start` (Signal) und `end`
(Gleis, Richtung oder Verschubbereich). Jedes Paar darf einmal vorkommen.
Das Präfix @ ist für Gruppentasten reserviert. Die IDs sind lokale Beispiele.
Vor der Busanbindung müssen Fahrstraßen, Rücknahmen, Verschlüsse und
Richtungsziele mit der Stationskonfiguration abgeglichen werden.

### Abnahme zu Kriterium 4

`make check` bestand mit neun C++-Suiten und 13 Python-Tests.
Geprüft wurden unter anderem 149 und 150 ms, beide Reihenfolgen,
Dauerkontakt, vollständiges Loslassen, Kontaktwechsel, dritte Berührung,
ungültige Kombinationen, alle sechs Gruppen, Verlust der Rückmeldung
und ungültige Pläne. `make check-gui` bestand mit fünf Offscreen-Tests.
Synthetische Qt-Touchereignisse prüften zwei getrennte Kontakt-IDs,
Start/Ziel, WGT und Abrutschen mit Rückkehr. Der Mausersatz wurde mit und
ohne Entwicklungsschalter geprüft. Bei Abbruch, Fokusverlust oder
Größenänderung wird die laufende Geste verworfen.

Kriterium 4 ist auf Softwareebene geprüft. Echte Mehrfingereingabe,
Treiberverhalten und Latenz am Zielgerät bleiben Teil von Kriterium 8.
Kriterium 9 ist um die Bedienung ergänzt. Übrige Kriterien wie in Phase 3.

## Phase 5

Die dynamische Übungsanlage arbeitet lokal. Sie öffnet keine seriellen
Geräte. In der [Umgebung aus Phase 3](#phase-3) im Projektverzeichnis starten.

```sh
python3 -m digital_panel.gui --simulate --dev-mouse
python3 -m digital_panel.gui --simulate --fullscreen
```

Der erste Aufruf ermöglicht die [Zweitastenbedienung mit der Maus](#phase-4).
Der zweite startet im Vollbild für Touch. F11 wechselt den Fenstermodus.
Die violette Bestätigung zeigt die erkannte Eingabe. Das Feld „Anlagenzustand“
zeigt die Reaktion der Simulation. Bei Ablehnung bleibt die Eingabe erkannt.

### Eine Fahrt ausprobieren

1. Anfangs ist B2 belegt, R9 zeigt B → A. S2 und G3 gemeinsam halten.
   W1 und W2 zeigen Umlauf und anschließend Abzweig. Erst dann leuchtet
   der Fahrweg in gelben Leuchtfeldern und S2 zeigt Langsamfahrt. Für G1 genügt die
   gerade Lage von W1. Das Signal zeigt dann Fahrt.
2. Beim Eintritt in V1 fällt S2 auf Halt. Nach dem Räumen von B2 und V1
   erscheint „ZUG“ am Zielgleis. Die Bahnhofsgleise bleiben unüberwacht.
   Die Zugmarkierung stammt aus dem Szenario und ist kein Freinachweis.
3. RWT und R9 gemeinsam halten. Bei freier Strecke wechselt die Anzeige
   über Räumrichtung und Wechselzustand auf A → B.
4. S1 und R9 gemeinsam halten. Der Zug fährt vom zuvor gewählten Gleis
   über V1, B2, B3 und B4 aus. Beim Übergang sind jeweils zwei Abschnitte
   gleichzeitig belegt. Nach der Ausfahrt RWT und R9 erneut betätigen.
5. Bei B → A „Zug einsetzen“ wählen. Der Zug fährt von B4 bis vor S2.
   Ein weiterer Zug ist im Einzugbetrieb dieser Übung gesperrt.

### Fehlerfälle und Wiederanlauf

- WGT stellt eine ungesperrte Weiche um. WSpT sperrt sie, WESpT löst
  die manuelle Sperre. Während der Fahrt sind Weichenbefehle gesperrt.
- HaGT oder FRT mit dem beteiligten Signal zieht die Freigabe zurück.
  Die Übung hält die Fahrt gesperrt. Es gibt keine automatische Auflösung.
- „AZ-Störung“ setzt AZ104 auf Störung. „Störung beheben“ stellt die
  Zählstelle wieder her. Eine unterbrochene Fahrt bleibt gesperrt.
- „Bus trennen“ verwirft alle Rückmeldungen und offenen Aufträge.
  Auch fehlende oder abgelaufene Daten führen zum Verbindungsverlust.
  „Verbinden“ synchronisiert die Zustände neu. Die Signale zeigen Halt.
  Eine unterbrochene Weichenbewegung oder Richtungsänderung ergibt
  Störung. Frühere Aufträge werden nicht wiederholt.
- „Reset Übung“ verwirft die komplette lokale Übung und erzeugt den
  Anfangszustand mit einem Zug vor S2. Das ist keine betriebliche
  Auflösung oder Rücksetzung eines Achszählers.

### Konfiguration und Grenzen

[scenario.json](../digital_panel/scenario.json) legt die Blöcke vom Bahnhof
nach außen, den Verschubbereich, Richtung, Signale, die Zählstelle für
Störungen und die benötigten Endlagen je Gleis fest. Andere Zuordnungen
mit `--simulate --plan PLAN.json --scenario SZENARIO.json` laden. Die
Gleise müssen über eindeutige next-Verbindungen zum Einfahrsignal führen.
Die angegebenen Weichen müssen zum jeweiligen Pfad passen. Platz für die
Übungssteuerung im unteren rechten Gleisfeld freihalten.

[Simulation](../digital_panel/simulation.py) spielt zeitgesteuerte
Zustandsfolgen für einen Zug und ein Bahnhofsende durch. Sie nutzt dasselbe
Anzeigemodell wie die Vorschau. Die Gegenstelle für den Rückwechsel wird
vereinfacht mitgespielt. Es gibt keine Nachbildung einzelner Achsimpulse,
Tokenabstimmung oder dauerhafter Verriegelungen. Die ESP32-Logik bleibt
unverändert. Kein Nachweis der Protokollkompatibilität oder Sicherheitsabnahme.

### Abnahme Phase 5

| Kriterium | Ergebnis |
| --- | --- |
| 1 Desktop-Simulation | Fenster und Vollbildwechsel mit aktiver Simulation im Qt-Test bestanden. Keine reale Busanbindung. |
| 2 USB und HAT | Offen für Phase 6. |
| 3 Gesamtbild | Fahrweg, Weichen und Blöcke in der Beispielansicht geprüft. Unüberwachte Gleise bleiben unbekannt. |
| 4 Zweitastenbedienung | Mausfolge S2 + G1 löst die simulierte Einfahrt aus. Bestehende Touchtests bestanden. |
| 5 Fehler und Wiederanlauf | Verlust, Timeout, Neusynchronisierung und Abbruch ohne Wiederholung am Modell geprüft. Telegrammtests der digitalen Anbindung offen. |
| 6 Zustandswechsel | Rundfahrt, Endlagen, Richtung, überlappende Belegung, Störung und Abbruch im Modell geprüft. Anzeige und Fehlerbedienung im GUI-Test geprüft. |
| 7 Physisches Pult | Native panel-Suite bestanden. Keine Firmwareänderung. |
| 8 Pi | Hardware, Dauertest und reale Touchlatenz offen. |
| 9 Dokumentation | Bedienung, Konfiguration, Grenzen und Prüfungen dieser Phase ergänzt. |

`make check` bestand mit neun C++-Suiten und 21 Python-Tests.
`make check-gui` bestand mit acht Offscreen-Tests.
