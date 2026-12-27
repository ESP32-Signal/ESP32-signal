# Verdrahtungsanforderungen für den Prüfstand

Bei vorhandener Signalversorgung muss der Ruhekontakt Rot speisen. Für die Ausfahrt führt die Versorgung über K1 COM, NC zu Rot und NO
zu Grün sowie K2 COM. K2 NO versorgt Gelb. Für die Einfahrt gilt dieselbe Schaltung mit K1 und K2 am Einfahrmodul X2. Damit hängt Gelb zusätzlich
von Grün ab. Die Software muss diese Bedingung ebenfalls prüfen.

Der MAX7219 kann die Anzeige nach einem CPU-Ausfall behalten. Eine unabhängige
Zeitüberwachung soll bei fehlendem Lebenszeichen die Matrixversorgung
abschalten. Rückspeisung über Datenleitungen ist bei der Auslegung zu prüfen.
Weichen benötigen eine unabhängige Antriebssperre gegen Bewegung bei Reset,
Relaisabfall und Spannungswiederkehr. Die Sperre muss vor erneuter Freigabe
wirken, auch während der Bootphase.

RS-485 als Linie mit Abschluss an beiden physischen Enden, MAX3485 mit
3,3 V und gemeinsamem DE und /RE. Der Ruhezustand muss Empfang sein.
Die vorgeschlagenen X8-Anschlüsse stehen in [GPIO.md](../GPIO.md).
