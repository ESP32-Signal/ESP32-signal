# ESP32-Signalanlage für die Gartenbahn

Entwicklungs- und Testsystem für 5 und 7¼ Zoll. **Keine zugelassene
Eisenbahnsicherungstechnik.** Phase 2 enthält die lokalen Steuerungen
für Blockposten, Einfahrt und Bahnhofsende. Das Fahrdienstleiterpult hat eine
eigene Rolle. Phase 3 ergänzt den RS-485-Transport und die Bussimulation.
Phase 4 verwaltet Streckenblöcke, Verschubbereiche und Weichenabschnitte.
Phase 5 ergänzt die [Streckenerlaubnis](docs/direction-management.md).
Phase 6 verwaltet [Fahrstraßen](docs/route-management.md) und Weichenverriegelungen.
Das [Gleisbildstellpult](docs/control-panel.md) ergänzt die physische
Zweitastenbedienung mit simulierten 32-Kanal-Baugruppen.
Für den gemeinsamen Betrieb sind Konfiguration v7 und Busprotokoll v3 nötig.
Die Simulation mit fünf bis sieben Teilnehmern läuft über `make check`.

| Befehl | Ergebnis |
| --- | --- |
| `make check` | Tests mit GNU Make, C++14-Compiler und Python 3.8+ |
| `pio run` | Standardziel rail für ESP32 mit Arduino |
| `pio run -e bench_panel` | Stellpultprüfstand mit seriellen Tastenmasken und LED-Ausgabe |
| `pio run -e bench_bus` | RS-485-Prüfprogramm, Adresse und Pins zunächst gesperrt |
| `pio run -e bench_x2 -e bench_x8` | Lokale Prüfstandziele für die vorhandenen Platinen |

Alle Ziele melden bei 115200 Baud zuerst ihren PlatformIO-Namen, etwa
`event=boot firmware=bench_x2`. Das Standardziel rail meldet danach `event=startup error=8 locked=1 outputs=disabled`.
Es fehlt bewusst ein Gerätespeicher mit geprüfter Konfiguration. Die Firmware
initialisiert keine Anlagenanschlüsse. Elektrische Ausgangszustände beim
Booten sind damit nicht garantiert.

Die Prüfstandziele `bench_x2` und `bench_x8` setzen alle Signalrelais auf Halt und protokollieren
Achsen seriell. Das X8 löscht zusätzlich beide Matrizen. Vor Verwendung
die [geänderte Belegung](GPIO.md) und den [Testplan](docs/test-plan.md)
prüfen. Keine Freigabe und keine Weichenbewegung im Prüfstandprogramm.

## Digitales Stellpult

Die [Qt-Quick-Anzeige](doc/DIGITAL_PANEL.md#phase-3) zeigt Bahnhof und Strecke gemeinsam.
Nach Installation von PySide6-Essentials startet `python3 -m digital_panel.gui --preview`
eine statische Vorschau ohne Buszugriff.
Mit `python3 -m digital_panel.gui --simulate --dev-mouse` startet die
[dynamische Übungsanlage](doc/DIGITAL_PANEL.md#phase-5) mit einem Zug vor S2.
Die [Zweitastenbedienung](doc/DIGITAL_PANEL.md#phase-4) lässt sich mit Touch oder zusätzlich `--dev-mouse` testen.

## Serielle Diagnose

Für alle fünf Ziele den Monitor mit `pio device monitor -b 115200` öffnen.
Befehle mit Enter abschicken (CR, LF oder CRLF). Beim Start erscheinen
Firmwarekennung, Neustartursache und GPIO-Belegung. Die Zahlen sind GPIO-Nummern.
`-1` bedeutet nicht zugewiesen. `active` bezeichnet einen initialisierten
Anschluss, unabhängig vom aktuellen Pegel. `reserved` und `disabled`
kennzeichnen ungenutzte oder deaktivierte Anschlüsse. Nur der Relaistest auf den Prüfständen schaltet Relais direkt.

| Gemeinsamer Befehl | Ausgabe |
| --- | --- |
| `help`, `status` | Verfügbare Befehle und Modulstatus |
| `resetreason` | Letzte Neustartursache, etwa `brownout` oder `power_on` |
| `heap`, `uptime` | Laufzeit in ms, freier und minimaler freier Heap in Byte |
| `log debug` | Laufzeit und Heap alle fünf Sekunden, periodische Prüfstandmeldungen einschalten |
| `log off` | Periodische Ausgaben ausschalten. Achsereignisse und Antworten bleiben aktiv. |

| Ziel | Zusätzliche Abfragen |
| --- | --- |
| `bench_x2`, `bench_x8` | `gpio` zeigt Kontaktpegel (X2 und X8 aktiv HIGH), `axle` Zähler, Teilpassage und Fehler je Zählstelle. `signals` zeigt die Signalrelais, `relays` alle Relais. |
| `bench_x8` | `matrix` meldet Initialisierung und Sollzustand beider Anzeigen. `points` zeigt die deaktivierten Weichenantriebe. |
| `bench_bus` | `bus` zeigt Kommunikationsstatistik, `gpio` die UART2-Pinzuordnung. |
| `bench_panel` | `gpio` zeigt Tasten- und LED-Masken, `panel` den Bedienstatus, `bus` die Statistik. `signals`, `points` und `routes` zeigen den synchronisierten Stationszustand. Die [Hex-Eingaben](docs/control-panel.md) bleiben verfügbar. |
| `rail` | Bei gesperrtem Start melden die Abfragen inaktiver Treiber `unavailable`. |

### Beide X8-Matrizen testen

Am getrennten Prüfstand in der seriellen Konsole von `bench_x8` mit 115200 Baud
`matrix test` eingeben. Zwei Sekunden lang zeigt die Einfahrt **E** und die
Ausfahrt **A**. Danach erscheinen auf beiden Anzeigen für je eine Sekunde
ein Schachbrettmuster und sein Negativ. Prüfe, ob jede LED einmal leuchtet
und einmal dunkel bleibt. Die MAX7219 liefern keine Rückmeldung.

Für die Messung am Oszilloskop sendet der Test alle 10 ms ein Datenpaket
(`refresh_ms=10` in der Startmeldung). Auf die steigende Flanke von GPIO15
(CLK) triggern. Pro Paket sind 16 Gruppen mit je 32 Takten und jeweils einem
Ladeimpuls auf GPIO16 (CS) zu erwarten. GPIO2 führt die Daten (DIN).

Nach vier Sekunden werden beide Anzeigen wieder dunkel. `matrix off` bricht
sofort ab. Der Test lässt die Relais unverändert und die Achszählung läuft weiter.

### RS485-Ausgang mit dem Oszilloskop prüfen

Nur mit `bench_x2` oder `bench_x8` am isolierten Prüfstand verwenden.
Vor dem Start vom Anlagenbus trennen. Der Test sendet Rohbytes ohne Token.
Ein zweites Modul ist für die Messung nicht erforderlich.

| Konsole (115200 Baud) | Funktion |
| --- | --- |
| `rs485` | UART2-Pins, Status und Anzahl der gesendeten Bytes anzeigen |
| `rs485 test` | Zehn Sekunden lang etwa alle 2 ms ein Byte `0x55` mit 19200 Baud, 8N1 senden |
| `rs485 off` | Keine weiteren Bytes senden. Ein laufendes Byte wird abgeschlossen. |

Am X2 auf GPIO27, am X8 auf GPIO19 (DE und /RE) triggern. TX liegt am
X2 auf GPIO26 und am X8 auf GPIO17. Das Wechselmuster dauert pro Byte
etwa 521 µs, die Bitzeit beträgt 52 µs. A und B am MAX3485 differenziell
messen. `sent` zählt vom UART-Treiber angenommene Bytes und bestätigt
keinen Empfang. Nach dem Test bleibt UART2 im Empfangsbetrieb.

### Signalrelais direkt testen

**Nur am vom Fahrbetrieb getrennten Prüfstand verwenden.** Der Test schaltet
das Relais unabhängig von der Signalsteuerung. Ein angeschlossenes Signal
kann trotz `locked=1` Fahrt zeigen. Vorher die [Belegung](GPIO.md) prüfen
und Weichenantriebe trennen.

- `relay 1` schaltet K1 für 1000 ms ein. Auf `bench_x2` sind die Nummern
  1 und 2 zulässig, auf `bench_x8` die Nummern 1 bis 8.
  K5–K7 schalten die Weichenrelais, K3, K4 und K8 die Reserve. Die Firmware kann
  nicht erkennen, ob die Antriebe getrennt sind.
- `relay off` beendet den laufenden Impuls vorzeitig.
- `relays` zeigt während des Tests `target=TEST` und die GPIO-Pegel.
  Beim X8 erscheinen K3–K8 bis zum ersten Einzeltest als `unused`.
  Danach bleibt der jeweilige Ausgang im Ruhezustand LOW.

Ein weiterer Start während des Impulses meldet `error=relay_busy` und
verlängert den Test nicht. Die Konsole meldet Ein- und Ausschalten mit
`event=relay`. Die Achszählung läuft weiter.

GPIO-Pegel liefern keine Rückmeldung über die mechanische Relaisstellung.
Die MAX7219 melden das sichtbare Bild nicht zurück. Die numerischen
Fehlercodes der Achszähler sind in [AxleFault](src/rail/axle.h) definiert.

Kein Modul benötigt ein OLED.
GPIO21 und GPIO22 bleiben beim neuen X8 für den MCP23017 vorgesehen.

## Dokumentation

- [Digitales Stellpult – Modell, Beispielanlage und Prüfergebnisse für Issue #1](doc/DIGITAL_PANEL.md)
- [Architektur der RS-485-Firmware](docs/architecture.md)
- [Konfiguration](docs/configuration.md), [Hardware](docs/hardware.md) und [Verdrahtung](docs/wiring.md)
- [Achszählung](docs/axle-counter.md) und [RS-485](docs/rs485-protocol.md)
- [Streckenerlaubnis](docs/direction-management.md) und [Fahrstraßen](docs/route-management.md)
- [Testplan](docs/test-plan.md), [offene Entscheidungen](docs/open-issues.md) und [Änderungen](CHANGELOG.md)
