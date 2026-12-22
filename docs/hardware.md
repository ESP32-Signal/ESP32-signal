# Hardwareplanung

| Rolle | K1 | K2 | K3 bis K5 | Reserve |
| --- | --- | --- | --- | --- |
| Blockposten | Richtung A | Richtung B | keine Antriebe | K3–K4 |
| Einfahrt | Rot/Grün | Gelb | keine Antriebe | K3–K4 |
| Bahnhof | Rot/Grün | Gelb | Weichen 1–3 | K6–K8 |

Die drei Anlagenrollen haben zwei Achskontakte und einen MAX3485. Einfahrt und Bahnhof
erhalten je einen MAX7219 mit 8×8-Matrix und 74AHCT125. Jede Weiche hat
zwei Endlagen und einen eigenen Detektor einschließlich Grenzzeichenbereich.
Die Treiberschnittstellen verwenden Relais- und Weichennummern ab 1.
Die Simulation trennt Stellauftrag und tatsächliche Rückmeldung.

Die [GPIO-Tabelle](../GPIO.md) trennt Prüfstand und Altziele. X2 besitzt
keine Reserverelais. Das X8 verwendet die bisherige Spiegelung und
Helligkeit 4 als Ausgangspunkt für eine einzelne Matrix. Die neue Firmware
benötigt kein OLED. Ein separates Bedienmodul benötigt Buszugang und eine
noch festzulegende Bedienoberfläche.

RelayBank initialisiert nur die beiden Signalrelais. beginDrive setzt für
jede Weiche eine extern bestätigte Trennung der Antriebsenergie und einen
bekannten Anfangswert voraus. Die Software kann diese Trennung nicht messen.
RelayPointDriver verwendet die alte Zuordnung Low für Gerade und High für
Abzweig. Andere Antriebe benötigen einen eigenen PointDriver. Bei Störung
wird keine Gegenbewegung befohlen. Eine unabhängige Abschaltung bleibt nötig.

DigitalDetector interpretiert den aktiven Eingang als frei. Nur der Zustand
FREE lässt Stellen zu. Ein einzelner digitaler Eingang kann ohne zusätzliche
Diagnose einen Leitungsfehler nicht sicher von einer Belegung unterscheiden.
