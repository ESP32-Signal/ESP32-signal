# GPIO-Belegung

## RS-485-Firmware

Die Profile in [profiles.cpp](src/rail/profiles.cpp) übernehmen die vorhandenen
Anschlüsse. Die folgende Tabelle hat für die neue Firmware Vorrang.

| Funktion | Block X2 | Bahnhof X8 |
| --- | --- | --- |
| K1 | 16 Signal A | 32 Ausfahrt Rot/Grün |
| K2 | 17 Signal B | 33 Ausfahrt Gelb |
| K3, K4 | fehlen | 25 Einfahrt Rot/Grün, 26 Einfahrt Gelb |
| K5, K6, K7 | fehlen | 27, 14, 12 Weichen 1–3 |
| K8 | fehlt | 13 Reserve |
| AZ1 A, B | 32, 33 aktiv HIGH mit externem Pull-up | 35, 36 (SVP) aktiv HIGH mit externem Pull-up |
| AZ2 A, B | entfällt | 4, 18 aktiv HIGH mit externem Pull-up |
| MAX7219 DIN, CLK, CS | entfällt | 2, 15, 16 |
| MAX3485 RX, TX, DE und /RE | 25, 26, 27 | 34, 17, 19 |
| MCP23017 SDA, SCL | entfällt | 21, 22 |
| Konsole TX, RX | 1, 3 | 1, 3 |

Am X2 den MAX3485 mit RO an GPIO25, DI an GPIO26 und DE sowie /RE gemeinsam
an GPIO27 anschließen. Vorher die frühere Paarungsverdrahtung an diesen Pins
trennen. `bench_x2` meldet die Zuordnung beim Start und lässt den Bus deaktiviert.

**Vor Umrüstung von v4 die Weichenantriebe trennen.** K3 und K4 sind jetzt
Signalrelais. K5 gehört zu Weiche 1. GPIO12 muss beim Booten Low bleiben.
Die Relais sind aktiv High. Der Prüfstand initialisiert am X8 beim Booten nur K1–K4.
K5–K8 werden einzeln beim ersten Test mit `relay 5` bis `relay 8` aktiviert.
Vor dem Test die Weichenantriebe trennen. Die neuen Anschlüsse für AZ2, Bus und I²C sind Vorschläge
im Profil stationX8 und müssen am konkreten Board geprüft werden.

Alle Achszählkontakte sind aktiv HIGH. Im Ruhezustand müssen die Eingänge LOW sein.
Die LM393-Lichtschranken haben pro Ausgang einen 4,7-kΩ-Pull-up nach 3,3 V.
Alle sechs Eingänge verwenden `INPUT` ohne interne Pull-Widerstände.
Die direkte Abtastung vermeidet I²C-Latenz.
Für AZ2 geschützte, gegebenenfalls galvanisch getrennte Empfänger vorsehen.
Lange Außenleitungen nicht direkt an GPIOs anschließen.

Am MCP23017 (0x20) sind Gerade, Abzweig und Frei in dieser Reihenfolge
für W1 auf GPA0–2, W2 auf GPA3–5 und W3 auf GPA6, GPA7, GPB0 vorgesehen.
Die Profilprüfung kontrolliert die Zuordnung. Der Prüfstand liest den
Expander noch nicht aus. Das separate Ziel bench_bus hat eigene Parameter.

Beide Matrizen sitzen an der Ausfahrt. Über 74AHCT125 gehen CLK und CS an
beide, DIN an EXIT_DISPLAY und dessen DOUT an ENTRY_DISPLAY. Bei umgekehrter
Kette entryFirst setzen. rotation, mirror und brightness gelten für die
Ausfahrt, entryRotation, entryMirror und entryBrightness für die Einfahrt.
