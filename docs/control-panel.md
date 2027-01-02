# Gleisbildstellpult für Simulation und Prüfstand

## Aufbau

CONTROL_PANEL ist Rolle 4 mit eigener RS-485-Adresse. DISPATCHER (3)
bleibt für die bisherigen Bedienaufträge erhalten. Ein Bahnhof kann
bis zu vier Pulte zulassen. Ein Pult bedient ein Bahnhofsende. Die
Knoten verwenden denselben Ring, die gleichen Streckenenden und dieselben
Zeitparameter. Wie das bisherige Pult nimmt jedes Pult an der dezentralen
Richtungsabstimmung teil. Der Ausfall eines Ringteilnehmers kann daher
die Streckenerlaubnis sperren. Keine Verriegelung wird dadurch aufgelöst.

```mermaid
flowchart LR
  Keys[32er Eingänge] --> IO[PanelIO]
  IO --> K[PanelKeys]
  K --> P[ControlPanel]
  P -->|Antrag| B[BusManager]
  B -->|bestätigter Zustand| P
  P --> L[Lokale Ausleuchtung]
  L --> IO
  IO --> LED[32er Ausgänge]
  B <--> R[RouteManager am Bahnhof]
  R --> W[PointController]
  R --> D[DirectionManager]
  R --> S[Beide MainSignal-Instanzen]
```

Der Bahnhof entscheidet anhand seiner eigenen Konfiguration und aktueller
Rückmeldungen. Die Fahrstraßen- und Signalverwaltung aus Phase 6 bleibt
zuständig. Ein Fahrbefehl am Pult schaltet keine Relais. Die autonome
Blocksteuerung verwendet weiterhin die ausgehandelte Streckenerlaubnis.
Für Richtung, Ausfahr- und Einfahrsignal werden getrennte logische Objekte
verwendet. Ein Antriebsausgang liefert keinen Nachweis der mechanischen Lage.

## Bedienung

Die Reihenfolge der beiden Tastendrücke ist beliebig. Der verdrahtete Start
und das Ziel der Kombination bestimmen die Fahrtrichtung. Beide Tasten
müssen nach der Entprellung mindestens für overlap gemeinsam gedrückt sein.
Alle Tasten loslassen und die Entprellzeit abwarten, bevor eine neue
Bedienung begonnen wird. Dauerbetätigung wiederholt keinen Antrag.

| Kombination | Wirkung | Beispielkanäle |
| --- | --- | --- |
| Start + Ziel | Zugeinfahrt | 1 + 3 |
| Start + Strecke | Zugausfahrt | 1 + 2 |
| Verschubsignal + Ziel | Verschub zur Strecke bzw. zum Bahnhof | 14 + 15 bzw. 18 + 19 |
| WGT + Weiche | Gegenlage zur bestätigten Lage anfordern | 5 + 4 |
| WSpT + Weiche | Einzelne Weiche sperren | 6 + 4 |
| WESpT + Weiche | Nur die manuelle Sperre aufheben | 7 + 4 |
| HaGT + Signal | Halt für Ausfahrt oder Einfahrt beantragen | 8 + 9 bzw. 8 + 16 |
| FRT + Start | Aktive Fahrstraße dieses Starts zurücknehmen | 10 + 1 |
| FRT + Verschubsignal | Aktive Verschubfahrstraße zurücknehmen | 10 + 14 oder 10 + 18 |
| RWT + Strecke | Ausgehende Richtung des zugeordneten Endes beantragen | 11 + 2 |
| StQT allein | Lokalen Summer quittieren, Ursache und Sperren bleiben bestehen | 13 |
| LT allein | Lampenprüfung bis Loslassen, eigener Testmelder | 12 |

Bei der Lampenprüfung sind die LED-Felder Testanzeigen. Der Summer bleibt
eine Störungsmeldung. LT und StQT lösen keine Busaufträge aus. Ein
Signalhalt am unbeteiligten Signal lässt die andere Fahrt unverändert.
FRT und HaGT mit betroffener Fahrt stellen auf Halt und bewahren die
Sperre. Die geprüfte manuelle Auflösung erfordert weiterhin RELEASE_ROUTE
vom zugeordneten DISPATCHER. Der Prüfstand mit nur zwei CONTROL_PANEL
besitzt dafür bewusst keine Taste.

Einzelweichenbedienung erfordert eine ruhende Fahrstraßensteuerung, gültige
Endlage, freien Weichenbereich und fehlende Sperre. Ein angenommener
Stellauftrag ist erst nach der Endlagenrückmeldung erfolgreich. Bei zwei
Anträgen entscheidet die Reihenfolge der Busübertragung. Der zweite
Auftrag wird gegen den dann gültigen Zustand geprüft. Eine Änderung an
derselben Weiche braucht einen neueren Anzeigestand.

```mermaid
stateDiagram-v2
  [*] --> Gesperrt
  Gesperrt --> Bereit: alles entprellt losgelassen
  Bereit --> Entprellen: erste Taste
  Entprellen --> Warten: stabile Taste
  Warten --> Ueberlappung: zweite Taste oder LT oder StQT
  Ueberlappung --> Ausloesen: gültig und Zeit erreicht
  Ueberlappung --> Gesperrt: mehrdeutig oder ungültig
  Warten --> Gesperrt: klemmt oder dritte Taste
  Ausloesen --> Gesperrt: einmalige Auswertung
  Warten --> Bereit: vollständig losgelassen
```

Bei Neustart gehaltene Tasten bleiben gesperrt. Die Diagnose für klemmende
Tasten arbeitet auch in der Sperre. Die Bedienlogik unterscheidet einen
ausstehenden Antrag und den letzten bestätigten Zustand. Halt und Rücknahme
können einen wartenden Bedienauftrag in der Ergebnisanzeige ersetzen.

## Ausleuchtung und Priorität

| Feld | Anzeige |
| --- | --- |
| Überwachter Abschnitt | frei dunkel, Einstellung weiß blinkend, gesicherte Fahrstraße weiß |
| Unüberwachtes Gleis | gelb blinkend, keine technische Freimeldung |
| Belegung | rot, auch bei gesicherter Fahrstraße |
| Unbekannt oder gestört | gelb blinkend, keine positive Anzeige |
| Gerade und Abzweig | bestätigte Lage weiß, ausschließlich das Stellziel weiß blinkend während MOVING |
| Weichenbereich | beide Felder rot bei Belegung, gelb blinkend bei ungültigen Rückmeldungen |
| Sperrmelder | gelb bei manueller Sperre oder Fahrstraßenreservierung |
| Signalwiederholer | HALT rot, FREI grün, FREI_REDUCED grün und gelb, SHUNTING weiß |
| Signalstörung | eigenes gelb blinkendes Feld, Wiederholer dunkel |
| Block | Richtungspfeil weiß, beantragte Richtung weiß blinkend, Belegung separat rot, Störung gelb blinkend |
| Diagnose | LINK, STUCK, IO_FAULT, Sammelstörung, Lampentest und optionaler BUZZER |

Fehlende Synchronisation verwirft positive Anzeigen. Bei gültigen Daten
haben Belegung und Störung Vorrang vor weißer Ausleuchtung. Bei gleichzeitig
bestätigter Belegung und Störung können getrennte rote und gelbe Felder
gleichzeitig leuchten. Der Sammelmelder wechselt bei Quittierung von Blinken
auf Dauerlicht. Alle Blinkphasen entstehen lokal mit dem Parameter blink.

## Konfiguration und Hardware

Konfiguration v6 ergänzt Config um panelRevision, panelCount und panels.
Bei Migration aus v5 die Konfiguration neu erzeugen. Ohne neue Pulte
bleiben die drei Felder null. Bei Verwendung der Pulte die gleiche
von null verschiedene Revision im Bahnhof und in den Pulten eintragen.
Bei Änderungen der Objektzuordnung die Revision gemeinsam erhöhen.
Die Freigabeliste enthält eindeutige Ringadressen. Die Pultkonfiguration
enthält controlledStation, station, stationEnd und line.

Wie die übrige Firmware verwendet das Pult typisierte C++-Datensätze.
PanelPlan enthält Name, Modulzahlen, Zeiten in ms, Tasten, Leuchtfelder
und Pfade. Der Aufrufer hält den Plan und den Katalog der Stationskonfiguration
während des Betriebs unverändert. ControlPanel::begin prüft beide mit
validatePanel. Die Prüfung umfasst die Ringzuordnung, Bankgrenzen,
Doppelbelegungen, bekannte Objekte, zulässige Farben und Funktionen sowie
eindeutige Start-Ziel-Paare und zugehörige Fahrstraßentypen.

Das [Beispiel Bahnhof A](../src/rail/panel_example.h) wird im
[ESP32-Prüfstand](../src/rail/panel_bench.cpp) und im Hosttest verwendet.
Station 1 bedient Strecke 9 und Bahnhof 10, Ende 1. Pulte 6 und 7
verwenden je zwei Eingangs- und Ausgangsmodule. Beispielwerte sind 10 ms
Entprellung, 20 ms Überlappung, 2000 ms Klemmzeit und 500 ms Blinkhalbperiode.
Die Tabelle oben nennt die Eingänge. Eingang 33 ist ein zweites WGT.

| Objekt | Kennung im Beispiel |
| --- | --- |
| Ausfahr- und Einfahrsignal | 1 und 2 |
| Weiche und Weichenabschnitt | 1 und 12 |
| Verschubbereich und Streckenblock | 1 und 2 im Abschnittsnamensraum |
| Einfahrt und Ausfahrt | Fahrstraßen 1 und 2 |
| Verschub zum Bahnhof und zur Strecke | Fahrstraßen 3 und 4 |

Ein Einfahrstart verweist auf Signal 2, ein Ausfahrstart auf das
Ausgangsgleis. Die Kombination mit Ziel oder Strecke unterscheidet diese
Funktionen. Ein Verschubstart verweist auf das zugehörige Signal.
Zielobjekte sind Gleisnummern. Ein Pfad verbindet die beiden physischen
Eingänge und die Fahrstraßen-ID. Lampen verwenden Ausgang, Feldfunktion,
Objekt-ID und Farbe. Die Kennung null ist für Gruppen und Diagnosen reserviert.

PanelIO liest und schreibt je Bank ein 32-Bit-Wort. Banknummern beginnen
bei null, Kanalnummern bei eins. Bit 0 der zweiten Bank bedeutet Kanal 33.
Gesetzte Bits bedeuten gedrückt bzw. eingeschaltet. Je Richtung sind
eine bis vier Bänke möglich. Treiber müssen blockierungsarm arbeiten,
Pegel umsetzen und Fehler über false melden. SimulatedPanelIO bietet
Bitmasken für getrennte Eingangs- und Ausgangsfehler. Der Bahnhof benötigt
für manuelle Sperren zusätzlich RouteStore::loadLocks und saveLocks.
Fehlende Unterstützung bei konfigurierten Weichen sperrt den Start.

## Kommunikation und Fehler

Das [Protokoll](rs485-protocol.md) überträgt vollständige, kompakte
Zustände und darin den Auftragsfortschritt. Die Anzeige ersetzt ihre
Daten nur durch ein geprüftes Telegramm der zugeordneten Station.
Bei ausbleibender Aktualisierung, Generationswechsel oder Baugruppenfehler
werden Bedienaufträge verworfen. Lokale Diagnose bleibt möglich. Erst ein
neuer kompletter Zustand schaltet die Bedienung wieder frei. Es gibt
keine automatische Wiederholung. Bei Ausfall eines Ausgangsmoduls kann
die Software dessen tatsächlichen LED-Zustand nicht garantieren.

## Prüfung

1. Im Projektverzeichnis `make check` ausführen. Für den Einzeltest
   `make .pio/host/panel && .pio/host/panel` verwenden. Der Test simuliert
   fünf Anlagenmodule, zwei Pulte und die serielle Leitung.
2. Mit `pio run -e bench_panel` das Prüfprogramm bauen. Die UART-Pins
   stehen auf −1. Ohne Bus bleibt sync=0. Das Standardziel rail bleibt gesperrt.
3. Am separat bestückten Prüfstand mit 115200 Baud zwei achtstellige
   Hexmasken mit einem Leerzeichen und Zeilenende senden. Nach Start
   `00000000 00000000` senden. Mit `00000800 00000000` LT drücken und
   mit zwei Nullmasken loslassen. Die Ausgabe zeigt beide LED-Wörter,
   Synchronisation, Testzustand, Antragsnummer und Ergebnisbits.
4. Erst mit verifizierten UART-Pins, eigenständiger Adresse und
   vollständig aufgebautem Testring die Busbedienung prüfen.
   `00000018 00000000` simuliert WGT und W1. Reale Antriebe vorher
   unabhängig sperren. Fehlende Teilnehmer dürfen keine Freigabe ergeben.

## Vor einem betrieblichen Einsatz

Offen sind der konkrete Erweiterungsbus, Treiber, Stromversorgung,
Strombegrenzung, Schutzbeschaltung, galvanische Trennung und die
Diagnosemöglichkeiten für Leitungs- und Lampenausfälle. Die Konfigurations-
und Sperrenspeicherung muss auf dem Zielgerät implementiert und bei
Spannungsausfall geprüft werden. Der Prüfstand verwendet simulierte E/A.

An der realen Anlage sind Kanalzuordnung, Kontaktprellen, Tastenfehler,
Lampenprüfung unter Volllast, Watchdog und Verhalten bei eingefrorener
Anzeige nachzuweisen. Beide pneumatischen Endlagen, mechanische
Verriegelung, Druckverlust, Stellzeiten und Freimeldungen einschließlich
Grenzzeichen prüfen. Bei getrennter Antriebsenergie die Signalausgänge,
Gelbverriegelung, Stellverbote und Rücknahmen durchspielen. Danach
Buslaufzeiten, Abschlüsse, Störfestigkeit, Teilausfälle, Wiederanlauf
und konkurrierende Bedienungen unter maximaler Last messen. Die
Simulation ersetzt weder diese Nachweise noch eine betriebliche Abnahme.
