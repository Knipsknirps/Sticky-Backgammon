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

## 2026-12-30 Firmware-Gerätetest (Sticky-Backgammon@820faf8)
Der Nutzer berichtet, die damalige Firmware erfolgreich auf seinem Gerät
getestet zu haben. Einzelne Eigenschaften oder Messwerte wurden nicht genannt.
Status: [HW]. Controller: SSD1677.
Quelle: Nutzerbericht vom 2026-12-30; Firmware:
https://github.com/Knipsknirps/Sticky-Backgammon/blob/820faf897a37978a3b6b9f443069668655efc784/firmware/bin/sticky_backgammon.bin

## 2026-12-30 Anzeige des Eröffnungswurfs (Sticky-Backgammon@257efec)
Die Simulation prüft für beide Startspieler, dass die angezeigten Würfel
den Spielwürfeln entsprechen und nach erfolgreichem Refresh 2,2 Sekunden
lang weder Spielerzüge noch Computerzüge ausgeführt werden. Ein simulierter
Refresh-Timeout startet die Anzeigezeit nicht vorzeitig.
Status: [SIM]. Controller: SSD1677.
Quelle: https://github.com/Knipsknirps/Sticky-Backgammon/blob/257efec3bc699ca418a635e08446e0d18cccbdfb/firmware/tests/sticky_sim_test.cpp

## 2026-12-30 Firmware mit Eröffnungsanzeige (Sticky-Backgammon@bdf3182)
Der Nutzer berichtet, die aktualisierte Firmware erfolgreich auf seinem Gerät
getestet zu haben. Einzelne Messergebnisse wurden nicht genannt.
Status: [HW]. Controller: SSD1677.
Quelle: Nutzerbericht vom 2026-12-30; Firmware:
https://github.com/Knipsknirps/Sticky-Backgammon/blob/bdf3182fc448a4ace8dbfaaeb8d2bba2c74f92d0/firmware/bin/sticky_backgammon.bin
