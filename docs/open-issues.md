# Offene Entscheidungen nach Phase 6

- Separate Einfahrplatine, Pult und vierkanaliger Blocknachfolger, Pegel, Bootzustände, nutzbare
  GPIOs und gegebenenfalls MCP23017. Die lokale Bereichsprüfung erkennt
  keine boardspezifisch reservierten Pins. X2 und X8 sind als lokale Prüfstandprofile hinterlegt.
- Weichenantrieb, unabhängige Sperre, Detektortechnik und Unterscheidung von
  Belegung und Leitungsfehler. Stellzeit am Prüfstand ermitteln.
- Kontaktgeometrie auf beiden Spurweiten, Entprellung und Passagezeiten,
  Matrixmontage, Helligkeit und externe Abschaltung.
- NVS oder LittleFS für RouteStore und Konfiguration, Watchdog,
  dauerhafter Speicher für ResetLog und serielle Bedienung.
- Busdimensionierung, Datenalter und Tokenregeneration am Prüfstand, verbindliche Zuordnung
  der Abschnittseigentümer, netzweite Prüfung und Zeiten der Richtungsabstimmung.
  Kapazitäten und Zuordnung eines Moduls zu genau einer Strecke prüfen.
- Zuordnung der frei gewordenen GPIOs, reale Stellpultbaugruppen und Busanschlüsse.
  Die Tasten des alten Bahnhofs und beide OLED-Anschlüsse entfallen.
- Mindestabfallzeit der Blockrelais und Nachweis der physischen Verriegelung.
  Bei Bedarf Darstellung mehrstelliger Gleisnummern festlegen.
