# Konfiguration v2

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
