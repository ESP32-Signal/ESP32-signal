# Streckenerlaubnis – Entwurf für Phase 5

Die Richtung bleibt nach Räumung erhalten. Bei Gegenantrag werden neue
Ausfahrten gesperrt. Bereits freigegebene Fahrten müssen berücksichtigt
werden. Lokaler Verschub ohne Streckenanspruch darf die Umkehr nicht sperren.

```mermaid
sequenceDiagram
  participant A as Ende A
  participant B as Ende B
  participant M as Alle Module
  B->>A: Gegenantrag
  A->>M: Räumen, neue Ausfahrten sperren
  M-->>A: Aktuelle Zähler und Freigaben
  A->>M: PREPARE mit Transaktion und Version
  M-->>A: ACK einschließlich beider Enden
  A->>M: COMMIT
  M-->>A: STATUS mit neuer Version
```

A bezeichnet hier das verhandelnde Ende. Voraussetzung sind erreichbare
Teilnehmer, freie Streckenblöcke, gültige ruhende Zählstellen und keine
wirksame Beanspruchung. Erst konsistente Bestätigungen erlauben neue
Fahrten. Timeout, Neustart oder Widerspruch sperren die Freigabe.
Die Entscheidung bei gleichzeitigen Anträgen ist noch festzulegen.
