# Fahrstraßen · Phase 6

Am Bahnhofsende übernimmt RouteManager den Aufruf von DirectionManager::poll.
Die übrigen Teilnehmer verwenden weiterhin DirectionManager. Die Simulation
verwendet getrennte Relaistreiber für die Ausfahrt am X8 und die Einfahrt
am X2. Beide Matrizen bleiben am X8. Der X2-Prüfstand bleibt auf Halt,
bis die Auswertung der Signalbefehle über RS485 implementiert ist.
Die Station liest AZ1 lokal und übernimmt AZ2 aus den
RS485-Grenzmeldungen des Einfahrmoduls. Sie prüft die beiden Grenzmeldungen des angrenzenden
Streckenblocks einschließlich Zählstellen, Richtung, Historie, Sitzung
und Ereignisnummer. Unbestätigte Daten liefern keine Freimeldung.

## Antrag und Verriegelung

Der bei DirectionManager::begin zugeordnete DISPATCHER darf Anträge
stellen, zurücknehmen und Auflösungen anfordern. Freigeschaltete
[Gleisbildstellpulte](control-panel.md) dürfen Anträge stellen und
zurücknehmen. Die Auflösung bleibt dem DISPATCHER vorbehalten. Strecke, Bahnhof,
Ende und Fahrstraßen-ID müssen passen. Alle Einträge nutzen denselben
Verschubbereich. Daher ist höchstens eine Fahrstraße je Ende aktiv, auch
wenn in der Konfliktmaske kein expliziter Ausschluss steht. Ein abgelehnter
Antrag wird nicht für eine spätere Freigabe vorgemerkt.

| Fahrstraße | Verschubbereich beim Stellen | Streckenblock | Richtung | Rückstellung |
| --- | --- | --- | --- | --- |
| Ausfahrt | frei | frei | neue Ausfahrt zulässig | AZ1 zur Strecke |
| Einfahrt | frei | belegt | ankommende Fahrt zulässig | AZ2 zum Bahnhof |
| Verschub zur Strecke | frei | kein Anspruch | lokal | AZ1 zur Strecke |
| Verschub zum Bahnhof | belegt | kein Anspruch | lokal | AZ1 zum Bahnhof |

```mermaid
stateDiagram-v2
  IDLE --> REQUESTED
  REQUESTED --> IDLE: Voraussetzungen fehlen
  REQUESTED --> SETTING: Weichen frei und Sperre gespeichert
  SETTING --> LOCKED: Endlagen bestätigt
  LOCKED --> CLEARED: Freigabe erneut geprüft
  CLEARED --> OCCUPIED: erste passende Achse
  OCCUPIED --> RELEASING: geprüfter Pultauftrag
  RELEASING --> IDLE: erneut frei und Speicher bestätigt
  SETTING --> FAULT
  LOCKED --> FAULT
  CLEARED --> FAULT
  OCCUPIED --> FAULT
  FAULT --> RELEASING: geprüfter Pultauftrag
```

Die benötigten Weichen bleiben gegen Einzelstellbefehle gesperrt.
Stellzeit und Endlagen überwacht PointController. Nach Freigabe ist eine
Belegung des Weichenabschnitts zulässig. Unbekannte Detektorzustände,
Endlagenverlust, Zählfehler, widersprüchliche Bewegung und Busunterbrechung
führen zu Halt und dunklen Matrizen bei erhaltener Sperre.

Eine Zugfahrt beansprucht die Strecke ab dem Stellen bis zur Auflösung.
Die verwendete Erlaubnisversion bleibt gebunden. holdsClaim prüft bei
laufender Fahrt die ursprüngliche Richtung einschließlich Räumphase.
Während der Bestätigung einer Achse dürfen die Abschnittsmeldungen kurz
auseinanderlaufen. Der letzte gültige Richtungsstatus jedes Teilnehmers
muss innerhalb von freshness liegen. Neue Fahrten benötigen die reguläre
Richtungsprüfung und die bestätigten Abschnittszustände aus der Tabelle.

## Anzeige und Auflösung

Beim Verschub bleiben beide Hauptsignale rot. Die zugehörige Matrix
wechselt jede Sekunde zwischen Gleis und Kreuzen. Bei der Einfahrt stellt
AZ2 das Signal auf Halt. Die Zielgleisanzeige bleibt bestehen, bis auch AZ1
eine Bewegung zum Bahnhof erfasst hat und Streckenblock, Verschubbereich
und benötigte Weichenabschnitte wieder frei sind. Das Erlöschen der Anzeige
löst die Fahrstraße nicht auf.

CANCEL_ROUTE zieht eine erteilte Freigabe zurück und hält die Sperre.
RELEASE_ROUTE verlangt nach örtlicher Prüfung einen eigenen Pultauftrag,
Halt, passende Endlagen, freie Weichenabschnitte, freien Verschubbereich
und bei Zugfahrten freien Streckenblock. Diese Bedingungen werden vor dem
Löschen nochmals geprüft. Ein abgelehnter Auftrag muss wiederholt werden.
Ein im Verschubbereich abgestelltes Fahrzeug verhindert daher auch nach
einer Verschubausfahrt die Auflösung. Ein direkter Wechsel zur Rückfahrt
unter Belegung ist bisher nicht vorgesehen.

ROUTE_STATUS meldet die Fahrstraßen-ID und den erreichten Zustand an den
Bus. Kurze Zwischenzustände können entfallen. Die Meldung dient der
Diagnose und erteilt keine Freigabe.

## Neustart und Speicher

RouteStore muss je Bahnhof und exakter Konfiguration atomar speichern.
Null bezeichnet einen ausdrücklich geprüften freien Start. Fehlende,
beschädigte oder unpassende Daten müssen als Lesefehler gemeldet werden.
Vor dem ersten Stellbefehl wird die Fahrstraßen-ID gespeichert. Ein
Neustart mit gespeicherter ID beginnt in FAULT mit Halt und reservierten
Weichen. Eine frühere Freigabe wird nie wiederhergestellt. Erst eine
erfolgreiche manuelle Auflösung darf die gespeicherte ID löschen.

Der Hosttest simuliert den Speicher. Die dauerhafte Geräteanbindung und
der betriebliche Startpfad fehlen weiterhin. Das Ziel rail bleibt gesperrt.
