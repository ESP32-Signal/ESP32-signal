# Testplan

Die neun Hosttests mit `make check` ausführen. console prüft die serielle
Eingabe und Zeitsteuerung. foundation prüft Startzustand, fehlenden Speicher, drei
Rollen, Version, Adressen, Grenzen, Teilnehmerzahl, Abschnitte, Zeitparameter,
Profiltrennung, doppelte Pins, Weichenanforderungen, Konfliktsymmetrie,
Zeitüberlauf, simulierte Ausgänge, Eingänge und Byteübertragung.

Alle ESP32-Ziele mit `pio run -e rail -e bench_x2 -e bench_x8 -e bench_entry_x2 -e bench_bus -e bench_panel` kompilieren.
Ein Build umfasst keinen Upload und keine elektrische Prüfung.

## Geplante Prüfungen

- Phase 2 prüft in der Simulation Prellen, Umkehr, Mehrfachachsen, Kontaktfehler, Stellzeit,
  Endlagen, gegenseitigen Ausschluss beider Grünsignale und Matrixphasen.
- Phase 3 injiziert CRC-Fehler, Verlust, Duplikate, Verspätung, Sequenzüberlauf,
  konkurrierende Tokens, Ausfälle und Wiederanmeldung.
- Phase 4 bilanziert Verschub, Teilbelegung, Grenzübertritt, negative Werte
  und Neustart unter Belegung.
- Phase 5 prüft Folgezüge, beide Richtungen, Gegenanträge, Räumung, lokalen
  Verschub und Abbruch in jeder Transaktionsphase.
- Phase 6 prüft Konflikte, Endlagenverlust, Signalrückstellung, gesperrte
  Weichen und manuelle Auflösung einschließlich Neustart.
- Phase 7 verbindet zwei Bahnhofsenden, zwei Einfahrten und mehrere
  Blockposten in einer Bussimulation. Danach getrennte Prüfstandstests.

## Durchgeführt in Phase 2 · Software

make check enthält zusätzlich local. Geprüft werden beide Achszählrichtungen,
Prellen, Rückzug, fehlende Überlappung, blockierte Kontakte, Neustart,
Zustandssprünge, Zeitüberlauf, Gleisanzeige, Verschubphasen, Relaisreihenfolge,
Freigabeablauf, Sperrzeit, Richtungswiderspruch, Stellzeit, Endlagenverlust,
Detektorzustände und Pultanträge. Ein GPIO-Modell liest die MAX7219-Wörter
am simulierten Takt mit. Es prüft auch die im Prüfstand ungenutzten Tasten- und I²C-Pins.

## Phase 2 · Prüfstand

Achszähler und Signalrelais wurden am Prüfstand getestet.
Der zusätzliche Einzeltest von K3–K8 am X8 steht noch aus. Die Messung der
Kontaktüberlappung und der kürzesten Impulse für beide Spurweiten steht
noch aus.

### Ablauf für Wiederholungsprüfungen

1. Antriebe unabhängig trennen, Verdrahtung gegen GPIO.md prüfen. Am X8
   beide Matrizen kaskadieren. Bootpegel und Relaisruhezustände messen.
2. Passendes Ziel bench_x2 oder bench_x8 bauen. Nach separatem Flashen
   serielle Ausgabe bei 115200 Baud prüfen. Alle Signalrelais müssen
   bis zum manuellen Test abgefallen bleiben. Am X8 müssen beide Matrizen dunkel bleiben.
   `signals` zeigt nur K1 und K2. K3 und K4 müssen bis zum Einzeltest in `relays` als `unused` erscheinen.
   Mit dem [Relaistest](../README.md#signalrelais-direkt-testen) jedes
   Relais einzeln prüfen (X2 K1–K2, X8 K1–K8). Nach einer Sekunde muss es wieder abfallen.
3. Am X8 müssen `gpio` und `axle` nur AZ1 (GPIO35/36) anzeigen.
   GPIO4 und GPIO18 bleiben unbeschaltet. Kontakte A, beide, B, frei und die umgekehrte Reihenfolge durchlaufen.
   Pro Passage muss seq einmal steigen. A zuerst zählt Richtung B.
   Testwerte 5 ms Entprellung und 2000 ms Passage sind unbestätigt.
4. Überlappung und kürzeste Impulse für beide Spurweiten messen. Serielle
   Ausgaben können die Abtastrate begrenzen. Die zufällige Prüfstandkennung
   ersetzt keine dauerhaft eindeutige Neustartkennung.

## Phase 3 · Software und ausstehende Leitungsprüfung

make check führt frame und bus aus. Der Codec-Test prüft alle 20 Typcodes
mit 0 bis 48 Nutzbytes auf Rahmenebene, Escaping, Überlänge, CRC und
Resynchronisation. Die Vierknoten-Simulation tickt in 1-ms-Schritten
mit 19200 Baud und zehn Leitungsbits pro Byte. Sie prüft Ringreihenfolge,
Kaltstart ohne ersten Teilnehmer, Verlust, Duplikat, CRC-Fehler, selektiven
Empfangsausfall, Ausfall und Neustart jeder Adresse, Zeit- und
Sequenzüberlauf, gerichtete Zustellung, Pultanträge, veraltete Signalbefehle
und Verwerfen einer wartenden Freigabe bei Tokenverlust.

Am Prüfstand mit getrennten Aktoren bench_bus gemäß configuration.md
konfigurieren. Mit 115200 Baud Diagnose lesen. DE/RE, letzte Stopbits,
Ruhepegel, Abschluss, tatsächliche Schutzzeit und maximale Umlaufzeit
messen. Ein Modul trennen und erneut starten. Erreichbarkeit, Wiederanlauf
und Kollisionsfreiheit am Logikanalysator prüfen. Keine Hardwareprüfung
ist durch einen erfolgreichen Build abgedeckt.

## Phase 4 · Abschnittstests

Die Suite sections verwendet zwei Stationsmodule, zwei Einfahrmodule und
einen Blockposten. Der Fünfknoten-Bus überträgt reale Protokollrahmen mit
simulierter Zeit. Die Tests prüfen lokale Kontaktfolgen und eingespeiste
kumulative Zählstände, Teilpassagen, Rückwärtsfahrten, lokalen Verschub,
den Übergang über AZ2, beide Fahrtrichtungen und gespiegelte Kontakte.

Fehlerfälle umfassen negative Bilanz, unplausible Richtungswechsel im selben
Meldeintervall, widersprüchliche Eigentümer, ungültige Sensoren, abgelaufene
Weichenfreimeldung, Neustart unter Belegung, einseitigen und vollständigen
Telegrammverlust, Duplikate, alte Sequenzen und Überlauf der Ereignisnummer.
Die Grundstellung wird auch bei unzulässigem Auftrag und Logfehler geprüft.

## Phase 5 · Richtungsprüfung

Das Ziel direction in make check nutzt die Topologie aus Phase 4 und den
simulierten RS-485-Bus. Es prüft beide Richtungen, Folgezugerlaubnis,
Räumung mit belegtem Block, verbleibende Ansprüche, lokalen Verschub,
gleichzeitige Anträge, Rücknahme, unvollständige Passage und Neustart.
Weitere Läufe verlieren gezielt PREPARE, ACK, COMMIT oder die abschließende
Statusmeldung. Ein Teilnehmer sendet nur noch Heartbeats. Die Erlaubnis muss
ablaufen. Ein sechster Teilnehmer prüft den Antrag über das Pult.

## Phase 6 · Fahrstraßenprüfung

Das Ziel routes verwendet fünf Anlagenmodule und ein Pult auf TestWire.
Es prüft Anträge ohne Erlaubnis, Konflikte, Stellauftrag, Endlagen,
Einzelstellversuche, erwartete Belegung, Rückstellung bei AZ1 und AZ2,
Zielgleisanzeige bis zur Räumung, beide Verschubrichtungen, falsche
Fahrtrichtung, Busverlust, Rücknahme, verweigerte und erfolgreiche
Auflösung, Statusrückmeldung, Speicherfehler und Neustart mit Sperre.
Der Speicher im Test bildet keinen Stromausfall während eines
Schreibvorgangs auf dem Gerät nach.

## Gleisbildstellpult

Das Ziel panel prüft in make check mit zwei Pulten die Tastenfolgen,
Konfigurationsfehler, Fahrtanforderungen, Weichenlagen und Sperren,
Signale, Rücknahme, Richtungswechsel, konkurrierende und wiederholte
Aufträge, Lampenpriorität sowie Ausfall und Wiederanmeldung. Die
[Prüfanleitung](control-panel.md) beschreibt den ESP32-Prüfstand
und die ausstehenden Messungen an der Anlage.
