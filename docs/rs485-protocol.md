# RS-485 – Entwurf für Phase 3

Phase 1 abstrahiert nur den nicht blockierenden Bytezugriff. Das Testmodell
verbindet zwei Teilnehmer mit einem ausstehenden Byte. Es simuliert weder
Leitungszeiten noch einen Tokenring.

Geplant ist ein zyklisches Senderecht in Reihenfolge der Teilnehmerliste.
Start, maximale Sendezeit, Verlust, Duplikate und Wiederanmeldung benötigen
vor Implementierung festgelegte Zeitgrenzen und Kollisionsregeln.
Tokenwiederkehr darf keine Fahrtfreigabe erneuern.

```mermaid
sequenceDiagram
  A->>B: TOKEN
  B->>A: AXLE_COUNTER_STATUS (Broadcast)
  B->>C: TOKEN
```

Geplante Feldfolge ist Version, Typ, Quelle, Ziel, Sequenz, Neustartkennung,
Länge, Nutzdaten und CRC-16. Kein Versand roher C++-Strukturen. Framing,
Bytefolge, Größen, CRC-Parameter und Typcodes bleiben bis Phase 3 offen.

| Zweck | Geplante Nachrichtentypen |
| --- | --- |
| Bus | HELLO, HEARTBEAT, TOKEN, MODULE_STATUS, FAULT_STATUS |
| Abschnitte | AXLE_COUNTER_STATUS, AXLE_EVENT, SECTION_STATUS |
| Richtung | DIRECTION_REQUEST, DIRECTION_PREPARE, DIRECTION_ACK, DIRECTION_COMMIT, DIRECTION_STATUS, DIRECTION_CANCEL |
| Bahnhof | ROUTE_REQUEST, ROUTE_STATUS, ROUTE_RELEASE, SIGNAL_COMMAND, SIGNAL_STATUS, POINT_STATUS |

Das eigenständige Fahrdienstleiterpult nimmt am Tokenring teil. Anträge für
Richtung, Fahrstraßenanforderung, Rücknahme und Auflösung gehen an das
konfigurierte Bahnhofsende. Der Empfänger muss Absender, Ziel, Zuordnung
und Aktualität prüfen. Rücknahme und Auflösung benötigen getrennte
Befehlswerte. OperatorRequest ist ein internes Datenmodell ohne Drahtformat.
