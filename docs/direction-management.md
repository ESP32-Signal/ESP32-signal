# Streckenerlaubnis · Phase 5

DirectionManager verwaltet pro Teilnehmer eine Strecke. ends[0] (A)
koordiniert den Wechsel. Der Tokenumlauf bleibt dezentral. Jeder Eintrag
in peers einschließlich Pult muss aktuelle Meldungen senden und zustimmen.
Alle Teilnehmer brauchen identische Enden und dieselbe Ringfolge.

A beantragt A→B, B beantragt B→A. Das Pult sendet seine Anforderung an
das zugeordnete Ende. Nur die in begin übergebene Pultadresse wird akzeptiert.
Bei zwei gleichzeitig vorliegenden Anträgen in NEUTRAL wartet A auf eine
Rücknahme. Vor dem eigenen Antrag berücksichtigt A noch die nächste Meldung
von B. Nach Beginn eines Wechsels führen Rücknahme und widersprüchliche
Abstimmungen zur Sperre. Es gibt keine automatische Rückkehr zur alten Version.

```mermaid
sequenceDiagram
  participant A as Ende A
  participant M as Übrige Teilnehmer einschließlich B
  M->>A: STATUS mit Gegenantrag von B
  A->>M: STATUS mit Räumrichtung und Transaktion
  M->>A: STATUS mit gleicher Transaktion und Räumbereitschaft
  A->>M: Aktueller STATUS, dann einzeln PREPARE
  M->>A: Je ein ACK
  A->>M: Einzeln COMMIT
  M->>A: STATUS mit neuer Richtung und Version
  A->>M: Abschließender STATUS
```

Der Startzustand ist NEUTRAL mit Version 0. Die erste Einstellung verwendet
CHANGE_PENDING. Bei einer Umkehr benennt DRAIN die bisherige Richtung.
Die Transaktion ist die nächste Version. Überlauf sperrt den Wechsel.
Ein Teilnehmer bestätigt nur nach eigener Prüfung. A übernimmt die neue
Version zuletzt. Erst übereinstimmende aktuelle Meldungen aller Knoten
erlauben die Verwendung. Nach Räumung bleibt die Richtung für Folgezüge
erhalten.

## Schnittstelle zur Fahrstraße

- DirectionManager::poll übernimmt Bus und Abschnittsverwaltung. Die
  Anwendung ruft es zyklisch auf und verarbeitet übrige Telegramme bei
  Rückgabe true. sections() bietet die bisherigen Prüf- und Resetfunktionen.
  Das Pult übergibt in axle.boot die Neustartkennung des Busses.
- lineClaim muss alle noch wirksamen Streckenansprüche enthalten, auch
  bereits freigegebene Fahrten vor der ersten Achse. Lokaler Verschub
  ohne Streckenanspruch zählt nicht. Ein belegter Verschubbereich allein
  verhindert den Wechsel nicht. Zähler müssen gültig und zur Abstimmung
  ohne laufende Passage sein. Alle Streckenblöcke müssen frei sein.
- allowsDeparture prüft die Richtung für neue Ausfahrten. Bei Gegenantrag
  sperrt es diese. allowsContinuation ist nur für bestehende Fahrten
  vorgesehen. Die Anwendung muss die Richtung, version(), örtliche
  Freimeldungen und Fahrstraßenverriegelungen vor jeder Verwendung prüfen.
  Keine der Abfragen schaltet ein Signal oder löst eine Fahrstraße auf.

## Zeitüberwachung und Wiederanlauf

Für Phase 5 muss freshness größer als vier Tokenumläufe im ungünstigsten
Fall sein und darf 0x7fffffff / (2 × peerCount) ms nicht überschreiten.
Abschnitt und Richtung wechseln sich ab. Nach einem gerichteten
Verhandlungstelegramm folgt beim nächsten Richtungstermin ein STATUS.
Zusätzlicher Pultverkehr muss in der Zeitplanung berücksichtigt werden.

Räumung darf bei aktuellen Meldungen auf belegte Blöcke warten. Ab PREPARE
überwacht A den Fortschritt mit zweimal freshness. Die übrigen Teilnehmer
berücksichtigen für die Einzelabfragen zusätzlich den Faktor peerCount.
Ausbleibender Richtungsstatus sperrt bereits nach freshness. Busfehler
mit Generationswechsel, Neustart oder Zählerfehler während einer aktiven
Transaktion oder Erlaubnis führen zu FAULT. Die Sperre bleibt bis zur
koordinierten Neuinitialisierung mit örtlicher Prüfung erhalten.
Die Simulation setzt regelmäßiges Polling und die gemeinsame Bussicht
aus dem [Protokoll](rs485-protocol.md) voraus.
