# Testplan

Phase 1 mit `make check` ausführen. Die vier alten Programme testen nur die
Bestandsfirmware. foundation prüft Startzustand, fehlenden Speicher, drei
Rollen, Version, Adressen, Grenzen, Teilnehmerzahl, Abschnitte, Zeitparameter,
Profiltrennung, doppelte Pins, Weichenanforderungen, Konfliktsymmetrie,
Zeitüberlauf, simulierte Ausgänge, Eingänge und Byteübertragung.

Alle ESP32-Ziele mit `pio run -e rail -e block -e bahnhof` kompilieren.
Ein Build umfasst keinen Upload und keine elektrische Prüfung.

## Geplante Prüfungen

- Phase 2 prüft Prellen, Umkehr, Mehrfachachsen, Kontaktfehler, Stellzeit,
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
