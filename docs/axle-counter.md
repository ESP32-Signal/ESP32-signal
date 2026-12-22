# Lokale Achszählung und geplante Abschnittsbilanz

Pro Zählstelle werden beide Kontakte unabhängig entprellt. Für überlappende
Kontakte gilt folgende Folge. Rückwärts durchlaufene Schritte
nehmen den Fortschritt zurück. Ein Rückzug auf die Ausgangsseite zählt nicht.

```mermaid
stateDiagram-v2
  Frei --> A
  A --> Beide
  Beide --> B
  B --> Frei: Passage oder Rückzug
  Frei --> B
  B --> Beide
  Beide --> A
  A --> Frei: vollständige Gegenfahrt oder Rückzug
```

AxleCounter speichert die Eintrittsseite. Nach Überlappung zählt nur das
Verlassen über die Gegenseite, unabhängig von Signal und Fahrtrichtung.
Der erste Rohimpuls setzt partial bis zur stabilen Ruhe. Ein einzelner
entprellter Kontakt ohne Überlappung ist mehrdeutig und sperrt die Zählstelle.
Beim Start müssen beide Kontakte für die Entprellzeit frei sein.
valid beschreibt ausschließlich die lokale Erfassung seit diesem Start.
Es bestätigt keine vollständige Abschnittshistorie. Ungültige Sprünge und Zeitüberschreitungen sperren
die Auswertung. Die Kontaktüberlappung ist noch zu messen.

## Geplant ab Phase 4

AZ1 zur Strecke erhöht nur den Verschubzähler. AZ2 zur Strecke verringert
ihn und erhöht den ersten Blockzähler. Gegenfahrten kehren die Vorzeichen um.
Nur der Abschnittseigentümer meldet frei, wenn beide Grenzen aktuell und
vollständig sind und die Bilanz null ist. Negative Bilanz bedeutet Fehler.
AxleSnapshot enthält beide kumulativen Richtungswerte, Ereignisnummer und
Neustartkennung. Nach Historienverlust bleibt die Freimeldung gesperrt,
bis eine örtlich geprüfte Grundstellung protokolliert wurde.
