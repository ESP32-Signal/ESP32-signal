# Entwurf für Phase 2 und 4

Pro Zählstelle werden beide Kontakte unabhängig entprellt. Für überlappende
Kontakte ist folgende Folge zu prüfen. Rückwärts durchlaufene Schritte
nehmen den Fortschritt zurück. Ein Rückzug auf die Ausgangsseite zählt nicht.

```mermaid
stateDiagram-v2
  Frei --> A
  A --> Beide
  Beide --> B
  B --> Frei: vollständige Passage
  Frei --> B
  B --> Beide
  Beide --> A
  A --> Frei: vollständige Gegenfahrt oder Rückzug
```

Der Automat muss die Eintrittsseite speichern und zwischen Rückzug und
Passage unterscheiden. Ungültige Sprünge und Zeitüberschreitungen sperren
die Auswertung. Die Kontaktüberlappung ist noch zu messen.

AZ1 zur Strecke erhöht nur den Verschubzähler. AZ2 zur Strecke verringert
ihn und erhöht den ersten Blockzähler. Gegenfahrten kehren die Vorzeichen um.
Nur der Abschnittseigentümer meldet frei, wenn beide Grenzen aktuell und
vollständig sind und die Bilanz null ist. Negative Bilanz bedeutet Fehler.
AxleSnapshot enthält beide kumulativen Richtungswerte, Ereignisnummer und
Neustartkennung. Nach Historienverlust bleibt die Freimeldung gesperrt,
bis eine örtlich geprüfte Grundstellung protokolliert wurde.
