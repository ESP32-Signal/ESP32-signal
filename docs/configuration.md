# Konfiguration v7

Version 7 entfernt das zweite lokale Kontaktpaar aus dem Hardwareprofil.
Ältere Datensätze für alle Rollen neu erzeugen. Der Bahnhof hat nur AZ1
und bezieht AZ2 über die erste Abschnittsgrenze vom Einfahrmodul.
Das RS485-Protokoll bleibt bei Version 3.

Version 6 ergänzt die [Stellpultzuordnung](control-panel.md) und die
Rolle CONTROL_PANEL. Datensätze neu erzeugen. Ohne neue Pulte bleiben
panelRevision, panelCount und panels null. Verwendet der Bahnhof Pulte,
Planrevision und freigegebene Adressen in den Stationsdaten eintragen.

Version 5 ändert das X8-Profil. Ältere Datensätze werden abgewiesen.
Das Profil mit stationX8() neu erstellen und die Verdrahtung anhand von
[GPIO.md](../GPIO.md) prüfen. Die Bustopologie bleibt unverändert.

Ein Config-Datensatz beschreibt ein Modul einer Strecke. Die Testfunktion
fixture in test/foundation.cpp zeigt die drei Anlagenrollen. Ihre Zahlen dienen nur
dem Test. Das Gerät lädt über ConfigStore. EmptyStore lehnt Zugriffe ab,
MemoryStore hält eine Kopie im RAM. Für NVS oder LittleFS müssen die Felder
explizit versioniert kodiert und auf Integrität geprüft werden.

- Adressen 1 bis 254, eigene Adresse in der Teilnehmerliste, zwei verschiedene
  Stationsadressen als Streckenenden. Startwert 19200 Baud.
- Vorläufige Kapazität pro Datensatz 32 Busteilnehmer, 16 Fahrstraßen und
  drei Weichen. IDs beginnen bei 1. Stations-ID und Endkennung verbinden
  Einfahr- und Stationsmodul logisch.
- adjacent enthält am Bahnhof nur den Verschubbereich, am Einfahrmodul
  zuerst Verschubbereich und dann Streckenblock, am Blockposten zwei
  Streckenblöcke. Der Eigentümer muss eine der beiden Grenzen sein.
  pointSections enthält die lokalen Weichenabschnitte.
- Bit 0 in pointMask bezeichnet Weiche 1, in conflicts die erste Tabellenzeile.
  Konflikte müssen symmetrisch sein. Gleis und Signalbegriff gehören zur Route.
- Zeiten in Millisekunden. Entprellung, Passage, Datenalter und gegebenenfalls
  Stellzeit sowie am Block die Relaisabfallzeit relayRelease müssen explizit gesetzt werden. Zeitvergleiche verwenden die
  Differenz zweier uint32_t-Werte innerhalb einer Überlaufperiode.
- Hardwareprofil mit ID, Betriebsart, GPIO, aktivem Pegel und Startzustand.
  GPIO −1 bedeutet unbestimmt. Eingänge verwenden UNSET als Startzustand,
  Antriebe ISOLATED, übrige Ausgänge INACTIVE. Matrixrotation in
  Vierteldrehungen, Spiegelung optional, Helligkeitswert 0 bis 15.
  Simulation überspringt die Pinprüfung und wird im Gerätemodus abgelehnt.

Die Fehlercodes 1 bis 9 bezeichnen Version, Identität, Bus, Zeiten, Topologie,
Hardwareprofil, Fahrstraße, Speicher und Betriebssperre. OK bestätigt nur
lokale Strukturprüfungen. Platinenfreigabe, netzweite Eindeutigkeit,
übereinstimmende Abschnittsgrenzen und entfernte Streckenreferenzen sind offen.

Version 2 ergänzt das Pult und die Relaisabfallzeit. Für DISPATCHER sind
Strecke, Station, Ende, Teilnehmerliste, Datenalter und controlledStation
erforderlich. Die Zieladresse muss eines der zwei Streckenenden sein.
Die Pultrolle besitzt keine Zählstelle, Abschnitte, Weichen oder Fahrstraßen.
Die zugehörige Simulation steht in test/local.cpp. Geräteprofile benötigen
zusätzlich die Buspins. Für X2 und X8 sind die Profilnummern 2 und 8 reserviert.
Die unvollständigen Prüfstandprofile sind keine Betriebskonfigurationen.

Die Matrix unterstützt die Gleise 1 bis 9. Mehrstellige Gleisnummern lehnt
die Prüfung ab. Die Abfallzeit muss am verwendeten Relais ermittelt werden.

## Version 3 und Busprüfung

busGuard ist die Schutzzeit in ms (1–1000, Vorgabe 5). Die Baudrate muss
zwischen 1200 und 1000000 liegen. freshness muss größer als Teilnehmerzahl
mal Zeitfenster und kleiner als 2³¹ ms sein. Alle Module benötigen dieselbe
Reihenfolge der Busadressen. Die Buspins verwenden HIGH_ACTIVE, RX hat
Startup::UNSET, TX und DE haben Startup::INACTIVE.

Das Ziel bench_bus hat absichtlich Adresse 0 und unbestimmte GPIOs.
Für einen isolierten Busprüfstand in platformio.ini je Gerät RAIL_ADDRESS,
RAIL_ROLE (0 Block, 1 Einfahrt, 2 Bahnhof, 3 DISPATCHER, 4 CONTROL_PANEL), RAIL_RX, RAIL_TX und
RAIL_DE nach geprüfter Verdrahtung setzen. RAIL_RING ist die identische
kommagetrennte Adressliste. RAIL_BAUD und RAIL_FRESHNESS geben Baudrate und
Datenalter in ms an. GPIO1 und 3 sind für die Diagnose reserviert. Keine
Anlagenausgänge anschließen. Das reine Busprogramm prüft keine Überschneidung
mit nicht verwendeten Anlagenanschlüssen. Bei gültigem Start wird NVS für
die Neustartkennung beschrieben.

## Version 4 und Abschnittsgrenzen

Jeder verwendete Eintrag in adjacent braucht zusätzlich neighborCounter,
localIn und remoteIn. Die Richtungswerte TOWARD_A oder TOWARD_B geben an,
welche Kontaktfolge an der jeweiligen Zählstelle in den Abschnitt führt.
Bei zwei Abschnitten an einer Zählstelle müssen die lokalen Richtungen
entgegengesetzt sein. Der Gegenpart übernimmt dieselbe ID, denselben Typ
und Eigentümer und vertauscht die lokale und entfernte Perspektive.
UNSET sperrt die Konfiguration. Beide Seiten prüfen die Zuordnung im Betrieb.

Für Anlagenmodule muss freshness größer als zwei volle Zeitfenster pro
Busteilnehmer sein. Bei fünf Teilnehmern, 19200 Baud und 5 ms Schutzzeit
entspricht das mehr als 870 ms. Die Simulation verwendet 1200 ms.
Das sind Testwerte. Zusätzlicher Nachrichtenverkehr verlängert die Zeit
zwischen zwei Meldungen. Ein vollständiges Beispiel mit spiegelverkehrtem
Bahnhofsende steht in test/sections.cpp.
