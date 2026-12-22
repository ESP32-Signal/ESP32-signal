# Hardwareplanung

| Rolle | K1 | K2 | K3 bis K5 | Reserve |
| --- | --- | --- | --- | --- |
| Blockposten | Richtung A | Richtung B | keine Antriebe | K3–K4 |
| Einfahrt | Rot/Grün | Gelb | keine Antriebe | K3–K4 |
| Bahnhof | Rot/Grün | Gelb | Weichen 1–3 | K6–K8 |

Alle Rollen haben zwei Achskontakte und einen MAX3485. Einfahrt und Bahnhof
erhalten je einen MAX7219 mit 8×8-Matrix und 74AHCT125. Jede Weiche hat
zwei Endlagen und einen eigenen Detektor einschließlich Grenzzeichenbereich.
Die Treiberschnittstellen verwenden Relais- und Weichennummern ab 1.
Die Simulation trennt Stellauftrag und tatsächliche Rückmeldung.

GPIO.md gilt nur für die Altziele. Es existiert noch kein freigegebenes
Hardwareprofil für die neue Anlage.
