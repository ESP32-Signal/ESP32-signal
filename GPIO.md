# GPIO-Belegung

## Phase 2 · gemeinsame Firmware

Die Profile in [profiles.cpp](src/rail/profiles.cpp) übernehmen die vorhandenen
Anschlüsse. Die folgende Tabelle hat für die neue Firmware Vorrang.

| Funktion | Block X2 | Bahnhof X8 |
| --- | --- | --- |
| K1 | 16 Signal A | 32 Ausfahrt Rot/Grün |
| K2 | 17 Signal B | 33 Ausfahrt Gelb |
| K3, K4 | fehlen | 25 Einfahrt Rot/Grün, 26 Einfahrt Gelb |
| K5, K6, K7 | fehlen | 27, 14, 12 Weichen 1–3 |
| K8 | fehlt | 13 Reserve |
| AZ1 A, B | 32, 33 mit internem Pull-up | 35, 36 |
| AZ2 A, B | entfällt | 4, 18 |
| MAX7219 DIN, CLK, CS | entfällt | 2, 15, 16 |
| MAX3485 RX, TX, DE und /RE | offen | 34, 17, 19 |
| MCP23017 SDA, SCL | entfällt | 21, 22 |
| Konsole TX, RX | 1, 3 | 1, 3 |

**Vor Umrüstung von v4 die Weichenantriebe trennen.** K3 und K4 sind jetzt
Signalrelais. K5 gehört zu Weiche 1. GPIO12 muss beim Booten Low bleiben.
Die Relais sind aktiv High. Der Prüfstand initialisiert am X8 K1–K4,
keine Antriebe. Die neuen Anschlüsse für AZ2, Bus und I²C sind Vorschläge
im Profil stationX8 und müssen am konkreten Board geprüft werden.

Beide Achszählstellen verwenden direkte Eingänge mit externen 10-kΩ-Pull-ups
an 3,3 V und aktivem Low. Die direkte Abtastung vermeidet I²C-Latenz.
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

## Historische Belegung für block und bahnhof

Die folgenden Angaben gelten ausschließlich für die bisherigen ESP-NOW-Ziele.

Jede Liste gehört zu einem Baustein. Ein GPIO hat darin genau eine Funktion.

Tasten und Achszähler schließen nach Masse. High zieht ein Relais an. Die Status-LED an GPIO23 leuchtet aktiv High. Das Bahnhofsmodul schaltet die Weichen- und Signalrelais. Das Blockmodul schaltet seine Signalrelais nicht.

Paarungskabel, beide Stecker gleich: Pin 1 Masse, Pin 2 TX, Pin 3 RX. Das Kabel kreuzt TX und RX.

GPIO34 bis GPIO39 haben keinen internen Pull-up. Dort liegt 10 kΩ nach 3,3 V.

## Blockmodul

ESP32_Relay_X2. Firmware: `pio run -e block`.

| GPIO | Funktion | Anmerkung |
| --- | --- | --- |
| 0 | Boot-Taste | Kurz löscht die Paarung von Seite A, lang (700 ms) die von Seite B. Beim Reset gedrückt gehalten startet der Bootloader. |
| 1 | Konsole TX | UART0, 115200 8N1 |
| 3 | Konsole RX | UART0 |
| 14 | Paarung Seite A, RX | |
| 16 | Relais 1 | Blocksignal Seite A |
| 17 | Relais 2 | Blocksignal Seite B |
| 21 | OLED SDA | SSD1306 128×64, I2C-Adresse 0x3C, Versorgung 3,3 V |
| 22 | OLED SCL | |
| 23 | Status-LED | Dauerlicht bei Paarung und erreichbarem Nachbarn, sonst Blinken |
| 25 | Paarung Seite B, RX | |
| 26 | Paarung Seite B, TX | |
| 27 | Paarung Seite A, TX | |
| 32 | Achszähler Kontakt A | Liegt auf der Seite zur Buchse A. Interner Pull-up. |
| 33 | Achszähler Kontakt B | Liegt auf der Seite zur Buchse B. Interner Pull-up. |

## Bahnhofsmodul

ESP32_Relay_X8. Firmware: `pio run -e bahnhof`.

Der Bahnhof koppelt nur über Seite B. Das ist die Strecke. Seite A hat keine Buchse.

Vier Relais sind die Signalrelais, vier stellen Weichen. Anzeige 1 (Ausfahrt) hängt mit DIN am ESP32. Anzeige 2 (Einfahrt) bekommt DIN vom DOUT der ersten Anzeige, CLK und CS sind gemeinsam. Versorgung der Matrizen 5 V.

| GPIO | Funktion | Anmerkung |
| --- | --- | --- |
| 0 | Boot-Taste | Kurz löscht die Paarung von Seite A, lang (700 ms) die von Seite B. Beim Reset gedrückt gehalten startet der Bootloader. |
| 1 | Konsole TX | UART0, 115200 8N1 |
| 2 | MAX7219 DIN | Anzeige 1, Ausfahrt. Strap-Pin. |
| 3 | Konsole RX | UART0 |
| 4 | Gleistaste 1 | Interner Pull-up. Mit der Streckentaste wird die Ausfahrt beantragt. |
| 5 | Streckentaste | Interner Pull-up. Strap-Pin. Beim Reset nicht gedrückt halten. |
| 12 | Relais 7 | Weiche 3. Strap-Pin, beim Start Low lassen. |
| 13 | Relais 8 | Weiche 4 |
| 14 | Relais 6 | Weiche 2 |
| 15 | MAX7219 CLK | Ruhepegel Low. Strap-Pin. |
| 16 | MAX7219 CS | Ruhepegel Low |
| 17 | Paarung Seite B, TX | Zur Strecke |
| 18 | Gleistaste 3 | Interner Pull-up |
| 19 | Einfahrtsignaltaste | Interner Pull-up. Mit einer Gleistaste wird das Einfahrtsignal gestellt. |
| 21 | OLED SDA | SSD1306 128×64, I2C-Adresse 0x3C, Versorgung 3,3 V |
| 22 | OLED SCL | |
| 23 | Status-LED | Dauerlicht bei Paarung und erreichbarem Nachbarn, sonst Blinken |
| 25 | Relais 3 | Einfahrt Halt/Frei. Low ist Halt, High ist Frei |
| 26 | Relais 4 | Einfahrt gelb. High nur bei Frei 40 |
| 27 | Relais 5 | Weiche 1 |
| 32 | Relais 1 | Ausfahrt Halt/Frei. Low ist Halt, High ist Frei |
| 33 | Relais 2 | Ausfahrt gelb. High nur bei Frei 40 |
| 34 | Paarung Seite B, RX | 10 kΩ nach 3,3 V |
| 35 | Achszähler Kontakt A | 10 kΩ nach 3,3 V |
| 36 | Achszähler Kontakt B | Zur Strecke. 10 kΩ nach 3,3 V |
| 39 | Gleistaste 2 | 10 kΩ nach 3,3 V |

Stellung 0 ist die Gerade, Stellung 1 der Abzweig. Low am Relais ist Stellung 0, High ist Stellung 1. Weiche 1 und 2 bilden den Ausfahrkopf zur Strecke: Weiche 1 in 0 führt auf Gleis 1, in 1 auf Weiche 2. Weiche 2 in 0 führt auf Gleis 2, in 1 auf Gleis 3. Weiche 3 und 4 bilden den Einfahrkopf in derselben Weise. Eine Fahrstraße stellt nur die Weichen ihres Kopfes. Die Relais werden gelegt, bevor das Ein- oder Ausfahrtsignal auf Frei geht.

| Fahrstraße | Weiche 1 | Weiche 2 | Weiche 3 | Weiche 4 |
| --- | --- | --- | --- | --- |
| Ausfahrt Gleis 1 | 0 | bleibt | bleibt | bleibt |
| Ausfahrt Gleis 2 | 1 | 0 | bleibt | bleibt |
| Ausfahrt Gleis 3 | 1 | 1 | bleibt | bleibt |
| Einfahrt Gleis 1 | bleibt | bleibt | 0 | bleibt |
| Einfahrt Gleis 2 | bleibt | bleibt | 1 | 0 |
| Einfahrt Gleis 3 | bleibt | bleibt | 1 | 1 |

Die Webseite wählt je Fahrstraße Frei oder Frei 40. Das Umschaltrelais liegt bei Halt in Ruhe und zieht bei Frei und Frei 40 an. Das gelbe Relais zieht nur bei Frei 40 an. Voreingestellt ist Frei für Gleis 1 und Frei 40 für Gleis 2 und 3.
