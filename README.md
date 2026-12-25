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
Für den gemeinsamen Betrieb sind Konfiguration v6 und Busprotokoll v3 nötig.
Die Simulation mit fünf bis sieben Teilnehmern läuft über `make check`.

| Befehl | Ergebnis |
| --- | --- |
| `make check` | Native Tests mit GNU Make und einem C++14-Compiler |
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

## Serielle Diagnose

Für `rail` den Monitor mit `pio device monitor -b 115200` öffnen. Befehle
mit Enter abschicken (CR, LF oder CRLF). Nach einem Reset erscheint die
Neustartursache. Die Diagnosebefehle lesen Zustände aus.

| Befehl | Ausgabe |
| --- | --- |
| `help`, `status` | Befehle und Modulstatus |
| `resetreason` | Letzte Neustartursache, etwa `brownout` oder `power_on` |
| `heap`, `uptime` | Laufzeit in ms, freier und minimaler freier Heap in Byte |
| `log debug`, `log off` | Zusätzliche Ausgabe alle fünf Sekunden ein- oder ausschalten |
| `gpio`, `axle`, `bus`, `signals`, `routes`, `points` | Bei gesperrtem Start meldet die Konsole `unavailable`. |

Die Prüfstandziele behalten ihre eigenen seriellen Formate. Kein Modul benötigt ein OLED.
GPIO21 und GPIO22 bleiben beim neuen X8 für den MCP23017 vorgesehen.

## Dokumentation

- [Architektur der RS-485-Firmware](docs/architecture.md)
- [Konfiguration](docs/configuration.md), [Hardware](docs/hardware.md) und [Verdrahtung](docs/wiring.md)
- [Achszählung](docs/axle-counter.md) und [RS-485](docs/rs485-protocol.md)
- [Streckenerlaubnis](docs/direction-management.md) und [Fahrstraßen](docs/route-management.md)
- [Testplan](docs/test-plan.md), [offene Entscheidungen](docs/open-issues.md) und [Änderungen](CHANGELOG.md)
