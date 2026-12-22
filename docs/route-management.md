# Fahrstraßen – Entwurf für Phase 6

```mermaid
stateDiagram-v2
  IDLE --> REQUESTED
  REQUESTED --> SETTING: konfliktfrei und Weichen frei
  SETTING --> LOCKED: Endlagen bestätigt
  LOCKED --> CLEARED: Abschnitte und Erlaubnis geprüft
  CLEARED --> OCCUPIED: erste Achse einer Zugfahrt
  OCCUPIED --> RELEASING: manuell geprüft
  RELEASING --> IDLE
  CLEARED --> FAULT: Endlage verloren
```

Die Tabelle legt Gleis und Begriff explizit fest. Die Einfahrt benötigt
eine aktuelle Freigabe des Bahnhofs. Bei Endlagenverlust oder abgelaufener
Freigabe folgen Halt und dunkle Matrix bei erhaltener Verriegelung.
Erwartete Belegung allein ist keine Endlagenstörung. Die erste gültige
Zugachse stellt das Signal zurück. Verschub erhält eine eigene Rückstellung.
Auflösung nur durch den Fahrdienstleiter bei gültigen Freimeldungen und
ohne Konflikt. Eine spätere automatische Auflösung benötigt Passagenachweis.
