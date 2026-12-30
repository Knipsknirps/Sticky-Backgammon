# Sticky-Erkenntnisse

## 2026-12-30 Schnelle Display-Updates (Sticky-Backgammon@4a798da)
Der Host-Test prüft unveränderte Bilder ohne erneute Übertragung, 40 schnelle
Vergleichs-Updates und anschließend ein vollständiges Update. Nach einem
simulierten BUSY-Timeout erfolgt der nächste Versuch vollständig. Die
tatsächliche Ghosting-Wirkung und die Wellenform sind nicht simuliert.
Status: [SIM]. Controller: SSD1677.
Quelle: https://github.com/Knipsknirps/Sticky-Backgammon/blob/4a798daebad880aacc002e6ab6bee0c4f10b05c7/firmware/tests/sticky_sim_test.cpp

## 2026-12-30 Endspielbewertung (Sticky-Backgammon@4a798da)
Eine kontaktfreie Endspielposition wird für alle 21 ungeordneten Würfelpaare
mit der Spielregellogik abgeglichen; eine vollständige Partie gegen Hard läuft
im Host-Test durch. Laufzeit und Spielstärke auf dem Gerät sind nicht gemessen.
Status: [SIM]. Controller: unabhängig.
Quelle: https://github.com/Knipsknirps/Sticky-Backgammon/blob/4a798daebad880aacc002e6ab6bee0c4f10b05c7/firmware/tests/core_test.cpp
