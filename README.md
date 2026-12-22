# ESP32-Signalanlage für die Gartenbahn

Entwicklungs- und Testsystem für 5 und 7¼ Zoll. **Keine zugelassene
Eisenbahnsicherungstechnik.** Phase 1 stellt den gemeinsamen Firmwarekern
für Blockposten, Einfahrsignal und Bahnhofsende bereit.

| Befehl | Ergebnis |
| --- | --- |
| `make check` | Native Tests mit GNU Make und einem C++14-Compiler |
| `pio run` | Neues Standardziel rail für ESP32 mit Arduino |
| `pio run -e block -e bahnhof` | Bisherige ESP-NOW-Firmware |

Das neue Ziel meldet bei 115200 Baud `event=startup error=8 locked=1 outputs=disabled`.
Es fehlt bewusst ein Gerätespeicher mit geprüfter Konfiguration. Die Firmware
initialisiert keine Anlagenanschlüsse. Elektrische Ausgangszustände beim
Booten sind damit nicht garantiert. Die Altziele haben eine andere Belegung
und dürfen nicht für die neue Verdrahtung verwendet werden.

## Dokumentation

- [Ausgangszustand und Architektur](docs/architecture.md)
- [Konfiguration](docs/configuration.md), [Hardware](docs/hardware.md) und [Verdrahtung](docs/wiring.md)
- [Achszählung](docs/axle-counter.md) und [RS-485](docs/rs485-protocol.md)
- [Streckenerlaubnis](docs/direction-management.md) und [Fahrstraßen](docs/route-management.md)
- [Testplan](docs/test-plan.md), [offene Entscheidungen](docs/open-issues.md) und [Änderungen](CHANGELOG.md)
