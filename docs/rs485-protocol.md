# RS-485 – Protokollversion 3

## Einfahrt X2 als eigener Teilnehmer

`pio run -e bench_entry_x2` baut den Prüfstand mit `exampleEntryX2()`
in src/rail/profiles.cpp. Beispielring 1–5, Strecke 9, Bahnhof 10, Ende 1.
Adresse 2 meldet sich als ENTRY_SIGNAL an. Der lokale Achszähler 102
liefert abwechselnd AXLE_COUNTER_STATUS für den Verschubbereich 1
(zum Bahnhof 1, Richtung A) und den Streckenblock 2 (zum Blockposten 3,
Richtung B). Beide Meldungen verwenden denselben Zählstand.
Vor Anschluss Ring, Adressen und [Verdrahtung](../GPIO.md) prüfen.
An der Konsole mit 115200 Baud `status`, `axle` und `bus` prüfen.
Eine Passage A→B muss B einmal erhöhen, B→A entsprechend A.
SIGNAL_COMMAND wird im Prüfstand verworfen. Die Relais bleiben auf Halt.

## Leitung und Rahmen

Alle Teilnehmer verwenden dieselbe geordnete Adressliste und Baudrate
(anfangs 19200, 8N1). UART2 betreibt den MAX3485 im Halbduplexbetrieb.
RTS steuert DE und /RE zusammen. Die Sendedaten werden als vollständiger
Rahmen in den UART-Puffer gelegt. Der UART-Treiber übernimmt den
Richtungswechsel. Empfang und Abfrage des Sendestatus warten null Ticks.

Jeder Rahmen beginnt und endet mit 0x7E. Zwischen den Grenzen werden
0x7E und 0x7D durch 0x7D und das Originalbyte XOR 0x20 ersetzt.
Mehrbytewerte einschließlich CRC sind Little Endian. Ohne Begrenzung
und Escaping sind es 20 bis 68 Byte, auf der Leitung höchstens 138 Byte
als konservative Puffergrenze. Ungültige Escape-Sequenzen, Länge,
Version, Typ und CRC verwerfen den Rahmen. Die nächste Grenze synchronisiert
den Decoder erneut.

| Offset | Bytes | Inhalt |
| --- | ---: | --- |
| 0 | 1 | Version 3 |
| 1 | 1 | Typ laut Tabelle |
| 2 | 1 | Quelle 1–254 |
| 3 | 1 | Ziel 1–254 oder 255 für Broadcast |
| 4 | 1 | Nächster Tokeninhaber in Ringreihenfolge |
| 5 | 1 | Nutzdatenlänge N von 0 bis 48 |
| 6 | 4 | Sequenz der Quelle |
| 10 | 4 | Neustartkennung der Quelle, ungleich null |
| 14 | 4 | Globale Nummer der Tokenübergabe |
| 18 | N | Nutzdaten |
| 18+N | 2 | CRC über Header und Nutzdaten vor Escaping |

CRC-16/CCITT-FALSE mit Polynom 0x1021, Initialwert 0xFFFF, ohne
Bitspiegelung und mit XOR-Out 0. Prüfwert für ASCII `123456789` ist 0x29B1.

## Nutzdaten

u8, u16, u32 und u64 bezeichnen vorzeichenlose Werte der angegebenen
Bitbreite. i32 ist vorzeichenbehaftet im Zweierkomplement. Enumwerte
entsprechen der Reihenfolge in types.h ab 0. Alle Nachrichten ohne E
gehen an Broadcast. E besteht aus der letzten beobachteten Neustartkennung
und Sequenz des Empfängers (je u32). BusManager setzt E beim Senden.
Die Tabelle definiert das Transportformat. Version 3 erweitert DIRECTION_STATUS.
Alle Teilnehmer müssen gemeinsam umgestellt werden.

| Typ | Name | Nutzdaten in Reihenfolge |
| ---: | --- | --- |
| 1 | HELLO | Rolle u8 |
| 2 | HEARTBEAT | leer |
| 3 | TOKEN | leer, Wiederanlauf |
| 4 | MODULE_STATUS | Rolle u8, Statusbits u16 |
| 5 | AXLE_COUNTER_STATUS | Grenzmeldung (35 Byte), nur von der Gegenseite |
| 6 | AXLE_EVENT | Zählstelle u16, Ereignis u32, Richtung u8 (0 nach A, 1 nach B) |
| 7 | SECTION_STATUS | Grenzmeldung, Zustand u8, Bilanz i32, Neustartkennung und Ereignis der Gegenseite je u32 (48 Byte), nur vom Eigentümer |
| 8 | DIRECTION_REQUEST | E, Pultdaten |
| 9 | DIRECTION_PREPARE | E, Richtungsdaten |
| 10 | DIRECTION_ACK | E, Richtungsdaten |
| 11 | DIRECTION_COMMIT | E, Richtungsdaten |
| 12 | DIRECTION_STATUS | Richtungsdaten, Flags u8, Ende A u8, Ende B u8 |
| 13 | DIRECTION_CANCEL | E, Pultdaten |
| 14 | ROUTE_REQUEST | E, Pultdaten |
| 15 | ROUTE_STATUS | Fahrstraße u16, Zustand u8 |
| 16 | ROUTE_RELEASE | E, Pultdaten |
| 17 | SIGNAL_COMMAND | E, Fahrstraße u16, Freigabeversion u32, Restzeit in ms u16, Begriff u8, Gleis u8 |
| 18 | SIGNAL_STATUS | Begriff u8, Gleis u8 |
| 19 | POINT_STATUS | Weichennummer u8, Lage u8, Freimeldung u8 |
| 20 | FAULT_STATUS | Fehlercode u16, Objekt-ID u16 |

### Grenzmeldung ab Version 2

| Offset im Nutzdatenbereich | Inhalt |
| --- | --- |
| 0 | Zählstellen-ID u16 |
| 2 | Ereignisnummer u32 |
| 6, 14 | Kumulative Achsen nach A und B, je u64 |
| 22 | Bit 0 gültig, Bit 1 unvollständige Passage |
| 23, 25 | Strecke und Abschnitt, je u16 |
| 27 | Adresse der anderen Grenze u8 |
| 28 | Bit 0 Verschubbereich, Bit 1 lokal nach B hinein, Bit 2 entfernt nach B hinein. Bei gelöschtem Richtungsbit führt A hinein. |
| 29 | Erwartete Zählstellen-ID der Gegenseite u16 |
| 31 | Historiennummer der Grenze ohne Eigentümerschaft u32 |
| 35, 36 | Nur Typ 7, SectionState u8 und Bilanz i32 |
| 40, 44 | Nur Typ 7, zuletzt berücksichtigte Neustartkennung und Ereignisnummer der Gegenseite |

Die lokale Neustartkennung steht im Rahmenkopf. Zusammen mit Adresse und
Ereignisnummer identifiziert sie den Zählstand. Typ 6 ist für Einzelereignisse
reserviert. Die Bilanz verwendet nur die kumulativen Meldungen 5 und 7.

Im alleinigen Abschnittsbetrieb erstellt SectionManager je Tokenübergabe eine aktuelle Meldung, sofern kein
HELLO, Wiederanlauf oder anderer Sendeauftrag ansteht. Bei zwei Abschnitten
wechselt die Auswahl nach jeder Meldung. Die normale Sendewarteschlange
lehnt Typ 5 und 7 ab. Ausbleibende Meldungen sperren nach freshness auch
bei laufenden Heartbeats die Freimeldung.

### Richtungs- und Pultdaten

Richtungsdaten enthalten Strecke u16, Transaktion u32, Erlaubnisversion
u32 und DirectionState u8. PREPARE, ACK und COMMIT gehen einzeln an
die betroffenen Teilnehmer. Ein Transporterfolg ist keine Zustimmung.

STATUS umfasst 14 Byte. Bit 0 bestätigt gültige Daten, Bit 1 die
Räumbereitschaft. Bits 2–3 kodieren den Antrag und Bits 4–5 das Wechselziel
(0 keines, 1 A→B, 2 B→A). Bits 6–7 bleiben null. Bei laufendem Wechsel
trägt STATUS noch die bisherige Version. PREPARE, ACK und COMMIT tragen
die Zielversion. Typen 9 bis 12 entstehen direkt beim Tokenzugriff.
Die [Streckenerlaubnis](direction-management.md) beschreibt die Abstimmung.

Pultdaten enthalten Strecke, Bahnhof, Ende und Fahrstraße (je u16)
sowie Aktion u8. Aktionen 0, 1 und 2 fordern eine Fahrstraße an,
nehmen den Antrag zurück oder beantragen die Auflösung. 3 und 4
beantragen A nach B bzw. B nach A. 5 nimmt den Richtungsantrag zurück.
Für Richtungsaktionen ist die Fahrstraßen-ID null. packRequest und
unpackRequest verbinden Pult und Station. Die Station muss die erwartete
Pultadresse übergeben und vor Ausführung alle Verriegelungen prüfen.

## Senderecht und Ausfall

Jedes gültige Telegramm übergibt das Token an den festen Nachfolger,
auch bei abweichendem Nutzdatenziel. Pro Zug ist genau ein Rahmen möglich.
Das erste reguläre Telegramm ist HELLO, danach folgt jeweils ein
wartendes Telegramm oder HEARTBEAT. Ein reines TOKEN dient der
Wiederherstellung. Es gibt keinen permanenten Busmaster.

```mermaid
sequenceDiagram
  participant A as Bahnhof
  participant B as Einfahrt
  participant C as Pult
  A->>B: TOKEN, Nachfolger B
  B->>C: HELLO, Nachfolger C
  C->>A: HELLO, Nachfolger A
  A->>B: HELLO, Nachfolger B
  B->>C: HEARTBEAT, Nachfolger C
  C->>A: ROUTE_REQUEST mit Empfängerbezug
```

Alle hören jedes Telegramm. Die Schutzzeit G beträgt voreingestellt 5 ms.
Ein Zeitfenster S ist ceil(138 × 10000 / Baudrate) + 3G in ms, bei 19200
also 87 ms. Im Normalfall darf der Nachfolger nach G Ruhe senden.
Beim Kaltstart wartet jeder auf Stille für (Listenindex + 1) × S.
Nach einer fehlenden Übergabe beginnt die Rangfolge beim Nachfolger
des ausgebliebenen Teilnehmers. Jeder weitere Kandidat wartet ein
zusätzliches S. Empfangene Bytes starten die Ruhezeit neu. Die nächste
Runde bietet auch dem ausgefallenen Knoten wieder das Token an.
Ein über S hinaus belegter eigener Sender stoppt den BusManager bis
zur erneuten Initialisierung.

```mermaid
stateDiagram-v2
  [*] --> Lauschen
  Lauschen --> Schutzzeit: eigenes Token
  Schutzzeit --> Senden: Bus ruhig
  Senden --> Lauschen: UART fertig
  Lauschen --> Wiederanlauf: Übergabe fehlt
  Wiederanlauf --> Lauschen: fremdes Telegramm
  Wiederanlauf --> Senden: eigenes Zeitfenster
  Senden --> Gesperrt: Sender hängt
```

## Aktualität und Grenzen

Sequenz und Übergabenummer zählen modulo 2³². Nur eine positive Differenz
kleiner als 2³¹ gilt als neuer. Das Prüfprogramm erhöht die Neustartkennung
in NVS unter rail-bus/boot. Bei Speicherfehler oder Überlauf bleibt es
gesperrt. Gelöschtes NVS oder Modultausch erfordert einen koordinierten
Neustart und erneute örtliche Prüfung.

Der erste Kontakt dient der Synchronisation. Doppelte und ältere Rahmen
erneuern keine Erreichbarkeit. Nach Lücken, Neustart, Wiederanlauf,
ungültigem Rahmen oder Teilnehmer-Timeout verwirft der Manager wartende
Daten und erhöht generation(). Betriebslogik muss bei Änderung aktuelle
Freigaben verwerfen. Ein neues Token erteilt keine Fahrtfreigabe.
Die Anwendung soll take unmittelbar nach poll aufrufen. Je ein Sende-
und Empfangsplatz ist vorhanden. Überlauf des Empfangsplatzes verwirft
beide Nachrichten. Ein belegter Sendeplatz lehnt weitere Anträge ab.

Ein Signalbefehl wird nur vom Bahnhof an die zugeordnete Einfahrt
transportiert. Die Restzeit wird um die Wartezeit beim Sender und
konservativ um das Alter der referenzierten Empfängersequenz gekürzt.
Bei Zeitablauf wird der Befehl verworfen. Versions- und Fahrstraßenprüfung
gehören zur späteren Betriebslogik. CRC und Adressprüfung bieten keine
Authentisierung. Das Verfahren setzt gemeinsame Sicht auf den Bus,
identische Listen und regelmäßiges Polling deutlich schneller als G voraus.
Getrennte Bussegmente, gleichzeitiger Wiederanschluss und dauerhafte
Störsender können Kollisionen verursachen. Die Simulation ersetzt keine
Messung von Laufzeiten und DE/RE auf der realen Leitung.

## Erweiterung für CONTROL_PANEL

Die Erweiterung behält Rahmenversion 3, Token, Empfängerbezug E,
Sequenzen, Neustartkennung und CRC bei. HELLO kennt zusätzlich Rolle 4.
Die bisherigen 17-Byte-Aufträge des DISPATCHER bleiben gültig. Vor
Verwendung der neuen Nachrichten alle Ringteilnehmer aktualisieren,
da ältere Empfänger unbekannte Typen verwerfen können.

| Typ | Name | Pultnutzdaten |
| ---: | --- | --- |
| 8 | DIRECTION_REQUEST | 31 Byte, Aktion 6 nach A oder 7 nach B |
| 14 | ROUTE_REQUEST | 31 Byte, Aktion 0 Antrag oder 1 Rücknahme |
| 21 | POINT_TOGGLE_REQUEST | 31 Byte, Aktion 2 |
| 22 | POINT_LOCK_REQUEST | 31 Byte, Aktion 3 |
| 23 | POINT_UNLOCK_REQUEST | 31 Byte, Aktion 4 |
| 24 | SIGNAL_STOP_REQUEST | 31 Byte, Aktion 5 |
| 25 | STATE_SNAPSHOT | 46 Byte, Broadcast einschließlich Auftragsergebnis |

Der gerichtete Auftrag enthält E an Offset 0, Strecke, Bahnhof, Ende,
Planrevision und Objekt ab Offset 8 (je u16), Aktion an 18 und anschließend
Antragsnummer, Snapshotnummer und Neustartkennung der Station (je u32).
Objekt ist die Fahrstraßen-ID, Weichennummer, Signal-ID oder Strecken-ID.
Der Bahnhof identifiziert Anträge anhand der Pultadresse, Neustartkennung
des Pults und aufsteigender Antragsnummer. Alte oder doppelte Anträge
führen keine zweite Aktion aus. Das Pult stoppt die Vergabe bei UINT32_MAX.
Nur der aktuelle oder unmittelbar vorherige, noch frische Snapshot derselben
Busgeneration und Station ist zulässig.

| Offset | STATE_SNAPSHOT |
| --- | --- |
| 0, 2, 4, 6 | Strecke, Bahnhof, Ende und Planrevision, je u16 |
| 8, 10, 11 | Fahrstraßen-ID u16, RouteState und RouteFault je u8 |
| 12, 13 | Verschubbereich und Streckenblock, je SectionState u8 |
| 14, 15, 16 | Ausfahrt und Einfahrt je Aspect u8, unbekannte Signale als Bitmaske |
| 17, 18, 19 | Richtung und Wechselziel je DirectionState u8, Reserve null |
| 20, 24, 28 | Je Weiche vier u8 für Lage, Stellziel, Belegung und Sperrung |
| 32 | Snapshotnummer u32 |
| 36, 37, 41, 45 | Ergebnis für Pultadresse u8, Pultstart u32, Antrag u32, Ergebnisbits u8 |

Die Ergebnisbits sind kumulativ. 1 bedeutet empfangen, 2 angenommen,
4 abgelehnt, 8 Ausführung begonnen, 16 erfolgreich und 32 fehlgeschlagen.
Ein abgeschlossener Auftrag kann mehrere Stufen in einer Meldung enthalten.
Nur Bit 16 meldet Erfolg. Für einen Fahrstraßenantrag bedeutet dies die
erteilte Freigabe, für eine Weiche das Erreichen der Endlage. Ergebnisse
mehrerer Pulte wechseln sich ab. Ohne Ergebnis bleiben die letzten zehn
Bytes null. Eine Störungsquittierung wirkt ausschließlich lokal.

Bei aktiviertem Pult bietet die Station jeden zweiten Abschnittstermin
für einen vollständigen Snapshot an. Dadurch bleiben der Abschnitt und
die Richtungsabstimmung im Umlauf. Unveränderte Daten können bis zur
Auffrischung übersprungen werden. Vier maximale Tokenumläufe bleiben
als Zeitreserve. Zusätzliche Warteschlangenaufträge und reale Messwerte
sind bei der Wahl von freshness einzurechnen. Keine LED-Blinkimpulse
werden übertragen. Die Zustandsmeldung ist keine Fahrterlaubnis.
