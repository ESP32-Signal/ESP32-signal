# GPIO-Belegung

## Eigenständige Einfahrt X2

Für `bench_entry_x2` liegt AZ2 direkt am X2 (A GPIO32, B GPIO33, aktiv HIGH).
K1 (GPIO16) schaltet Rot/Grün, K2 (GPIO17) Gelb. Beide bleiben im Test LOW.
MAX3485 wie beim Block X2 an GPIO25/26/27 anschließen. Am X8 entfallen
für diese Variante die Leitungen zu AZ2 und die Einfahrrelais K3/K4.
Beide Matrizen bleiben am X8. Die X8-Spalte unten beschreibt weiterhin
den lokalen Prüfstand `bench_x8`.

## RS-485-Firmware

Die Profile in [profiles.cpp](src/rail/profiles.cpp) übernehmen die vorhandenen
Anschlüsse. Die folgende Tabelle hat für die neue Firmware Vorrang.

| Funktion | Block X2 | Einfahrt X2 | Bahnhof X8 |
| --- | --- | --- | --- |
| K1 | 16 Signal A | 16 Einfahrt Rot/Grün | 32 Ausfahrt Rot/Grün |
| K2 | 17 Signal B | 17 Einfahrt Gelb | 33 Ausfahrt Gelb |
| K3, K4 | n.c. | n.c. | 25 Einfahrt Rot/Grün, 26 Einfahrt Gelb |
| K5, K6, K7 | n.c. | n.c. | 27, 14, 12 Weichen 1–3 |
| K8 | n.c. | n.c. | 13 Reserve |
| AZ1 A, B | 32, 33 aktiv HIGH mit externem Pull-up | n.c. | 35, 36 (SVP) aktiv HIGH mit externem Pull-up |
| AZ2 A, B | n.c. | 32, 33 aktiv HIGH mit externem Pull-up | vom X2 über RS485 |
| MAX7219 DIN, CLK, CS | n.c. | n.c. | 2, 15, 16 |
| MAX3485 RX, TX, DE und /RE | 25, 26, 27 | 25, 26, 27 | 34, 17, 19 |
| MCP23017 SDA, SCL | n.c. | n.c. | 21, 22 |
| Konsole TX, RX | 1, 3 | 1, 3 | 1, 3 |

## Stiftleisten in Draufsicht

Blick auf die Bauteilseite wie in der Vorlage `esp32_relay_x8_headers.png`.
Die Antenne liegt oben, die separate 6-polige Leiste unten. Links und rechts
vom ESP32 sitzen jeweils 20 Pins in zehn Reihen. Die Reihennummern dienen
der Orientierung. Fett markiert sind die fest verdrahteten Relais.

G steht für GPIO, SVP für GPIO36 und SVN für GPIO39.

### X2 – Block und Einfahrt

Bei zwei Funktionen steht links vom Schrägstrich der Block und rechts die Einfahrt.

| Reihe | Links außen | Links innen | ESP32 | Rechts innen | Rechts außen |
| ---: | ---: | :--- | :---: | ---: | :--- |
| 1 | 3V3<br>**3,3 V** | GND<br>**Masse** | Antenne | GND<br>**Masse** | G23<br>**Board-LED** |
| 2 | SVP<br>— | EN<br>**Chip Enable** |  | G22<br>— | TXD<br>**Konsole TX** |
| 3 | G34<br>— | SVN<br>— |  | RXD<br>**Konsole RX** | G21<br>— |
| 4 | G32<br>**AZ1 A / AZ2 A** | G35<br>— |  | GND<br>**Masse** | G19<br>— |
| 5 | G25<br>**RS485 RX (RO)** | G33<br>AZ1 B / AZ2 B | ESP32 | G18<br>— | G5<br>— |
| 6 | G27<br>**RS485 DE und /RE** | G26<br>RS485 TX (DI) |  | G17<br>**K2** **Signal B / Gelb** | G16<br>**K1** **Signal A / Rot-Grün** |
| 7 | G12<br>— | G14<br>— |  | G4<br>— | G0<br>— |
| 8 | SD2<br>Flash | G13<br>— |  | G2<br>— | G15<br>— |
| 9 | CMD<br>Flash | SD3<br>Flash |  | SD1<br>Flash | SD0<br>Flash |
| 10 | GND<br>**Masse** | 5V<br>**5 V** | ↓ 6-polige Leiste | CLK<br>Flash | 3V3<br>**3,3 V** |

### X8 – Bahnhof

Die mit † markierten Anschlüsse entfallen bei eigenständiger Einfahrt X2.

| Reihe | Links außen | Links innen | ESP32 | Rechts innen | Rechts außen |
| ---: | ---: | :--- | :---: | ---: | :--- |
| 1 | 3V3<br>**3,3 V** | GND<br>**Masse** | Antenne | GND<br>**Masse** | G23<br>**Board-LED** |
| 2 | SVP<br>**AZ1 B** | EN<br>**Chip Enable** |  | G22<br>**MCP23017 SCL** | TXD<br>**Konsole TX** |
| 3 | G34<br>**RS485 RX (RO)** | SVN<br>— |  | RXD<br>**Konsole RX** | G21<br>**MCP23017 SDA** |
| 4 | G32<br>**K1** **Ausfahrt Rot/Grün** | G35<br>**AZ1 A** |  | GND<br>**Masse** | G19<br>**RS485 DE und /RE** |
| 5 | G25<br>**K3** **Einfahrt Rot/Grün†** | G33<br>**K2** Ausfahrt Gelb | ESP32 | G18<br>— | G5<br>— |
| 6 | G27<br>**K5** **Weiche 1 | G26<br>****K4** **Einfahrt Gelb†** |  | G17<br>**RS485 TX (DI)** | G16<br>**MAX7219 CS** |
| 7 | G12<br>**K7** **Weiche 3** | G14<br>**K6** **Weiche 2** |  | G4<br>— | G0<br>— |
| 8 | SD2<br>Flash | G13<br>**K8** Reserve |  | G2<br>**MAX7219 DIN** | G15<br>**MAX7219 CLK** |
| 9 | CMD<br>Flash | SD3<br>Flash |  | SD1<br>Flash | SD0<br>Flash |
| 10 | GND<br>**Masse** | 5V<br>**5 V** | ↓ 6-polige Leiste | CLK<br>Flash | 3V3<br>**3,3 V** |


## Hinweise zur Verdrahtung

Am X2 den MAX3485 mit RO an GPIO25, DI an GPIO26 und DE sowie /RE gemeinsam
an GPIO27 anschließen. Vorher die frühere Paarungsverdrahtung an diesen Pins
trennen. `bench_x2` meldet die Zuordnung beim Start und lässt den Bus deaktiviert.

**Vor Umrüstung von v4 die Weichenantriebe trennen.** K3 und K4 sind jetzt
Signalrelais. K5 gehört zu Weiche 1. GPIO12 muss beim Booten Low bleiben.
Die Relais sind aktiv High. Der Prüfstand initialisiert am X8 beim Booten nur K1–K4.
K5–K8 werden einzeln beim ersten Test mit `relay 5` bis `relay 8` aktiviert.
Vor dem Test die Weichenantriebe trennen. Die neuen Anschlüsse für Bus und I²C sind Vorschläge
im Profil stationX8 und müssen am konkreten Board geprüft werden.

Alle Achszählkontakte sind aktiv HIGH. Im Ruhezustand müssen die Eingänge LOW sein.
Die LM393-Lichtschranken haben pro Ausgang einen 4,7-kΩ-Pull-up nach 3,3 V.
Beide Eingänge je Modul verwenden `INPUT` ohne interne Pull-Widerstände.
Die direkte Abtastung vermeidet I²C-Latenz.
Am X8 bleiben GPIO4 und GPIO18 unbeschaltet. AZ2 wird direkt am X2 angeschlossen.
Lange Außenleitungen nicht direkt an GPIOs anschließen.

Am MCP23017 (0x20) sind Gerade, Abzweig und Frei in dieser Reihenfolge
für W1 auf GPA0–2, W2 auf GPA3–5 und W3 auf GPA6, GPA7, GPB0 vorgesehen.
Die Profilprüfung kontrolliert die Zuordnung. Der Prüfstand liest den
Expander noch nicht aus. Das separate Ziel bench_bus hat eigene Parameter.

Beide Matrizen sitzen an der Ausfahrt. Über 74AHCT125 gehen CLK und CS an
beide, DIN an EXIT_DISPLAY und dessen DOUT an ENTRY_DISPLAY. Bei umgekehrter
Kette entryFirst setzen. rotation, mirror und brightness gelten für die
Ausfahrt, entryRotation, entryMirror und entryBrightness für die Einfahrt.
