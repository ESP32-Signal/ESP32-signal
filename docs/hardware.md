# Hardwareplanung

Die [GPIO-Tabelle](../GPIO.md) beschreibt die Prüfstandprofile. Der Blockposten
X2 verwendet K1 und K2 für Richtung A und B. Der Bahnhof X8 verwendet
K1/K2 für die Ausfahrt und K5–K7 für drei Weichen. K3, K4 und K8 bleiben
Reserve. Die Einfahrt verwendet K1/K2 am eigenen X2. Beide MAX7219
bleiben in einer Kette am X8.
Relais- und Weichennummern beginnen bei 1.

RelayBank initialisiert nur die Signalrelais. beginDrive setzt für
jede Weiche eine extern bestätigte Trennung der Antriebsenergie und einen
bekannten Anfangswert voraus. Die Software kann diese Trennung nicht messen.
RelayPointDriver verwendet die alte Zuordnung Low für Gerade und High für
Abzweig. Andere Antriebe benötigen einen eigenen PointDriver. Bei Störung
wird keine Gegenbewegung befohlen. Eine unabhängige Abschaltung bleibt nötig.

DigitalDetector interpretiert den aktiven Eingang als frei. Nur der Zustand
FREE lässt Stellen zu. Ein einzelner digitaler Eingang kann ohne zusätzliche
Diagnose einen Leitungsfehler nicht sicher von einer Belegung unterscheiden.
