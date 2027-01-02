# Von der Planung zum Pull Request

1. In [Issues](https://github.com/ESP32-Signal/ESP32-signal/issues/new/choose) „Entwicklungsauftrag“ wählen. Ziel, vereinbarte Entscheidungen und messbare Abnahmekriterien eintragen. Das Repository ist öffentlich; keine privaten Chatverläufe oder Zugangsdaten veröffentlichen.
2. In VS Code den Projektordner öffnen. GitHub CLI oder GitHub-Integration authentifizieren. Zugriff mit `gh issue view N --repo ESP32-Signal/ESP32-signal` prüfen (N ersetzen).
3. Codex mit „Setze Issue #N um und prüfe die Abnahmekriterien“ beauftragen. Ein Issue allein startet keine Ausführung.
4. Änderungen und Testergebnisse prüfen, Arbeitsbranch pushen und PR gegen main erstellen. Bei vollständiger Umsetzung `Closes #N`, bei Teilarbeiten `Refs #N` verwenden.
5. In ChatGPT „Prüfe Pull Request #P gegen Issue #N“ anfordern. Offene Punkte vor dem Merge klären. Dauerhafte technische Entscheidungen in [DECISIONS.md](DECISIONS.md) ergänzen.

GitHub verbindet beide Arbeitsumgebungen über veröffentlichte Inhalte. Lokale Änderungen und Chatverläufe werden nicht automatisch übertragen.
