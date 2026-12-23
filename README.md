# Sticky Backgammon

Eigenständige Backgammon-Firmware für das Seeed Studio reTerminal Sticky
(ESP32-S3, 800 × 480 E-Paper und GT911-Touchscreen). Das Spiel läuft ohne
CrossPlay-Installation; für **Nearby** kann es über ESP-NOW mit CrossPlay
Backgammon kommunizieren.

## Firmware bauen

Benötigt werden Python 3 und PlatformIO Core 6.2 oder neuer. PlatformIO lädt
beim ersten Build die ESP32-Toolchain und das Arduino-Framework herunter.

```sh
python3 -m pip install platformio
./firmware/tests/run.sh
./firmware/build.sh
```

Das Build-Skript erstellt zwei vollständige Flash-Images:

- `firmware/bin/reterminal-sticky-backgammon-ssd1677.bin`
- `firmware/bin/reterminal-sticky-backgammon-ssd2677.bin`

Die Sticky-Geräte wurden mit beiden E-Paper-Controllern ausgeliefert. Vor dem
Flashen muss der passende Controller des eigenen Geräts ermittelt werden; die
Images sind nicht austauschbar. Die derzeitige Firmware kennt den Paneltyp
nicht automatisch.
Der GitHub-Actions-Build stellt beide Dateien zusätzlich als Workflow-Artefakt
bereit.

## Flashen

Das vollständige Image enthält Bootloader, Partitionstabelle und Anwendung.
Mit `esptool` und dem passenden seriellen Port schreiben:

```sh
esptool.py --chip esp32s3 -p PORT -b 460800 \
  --before default_reset --after hard_reset \
  write_flash --flash_mode dio --flash_size 32MB --flash_freq 80m \
  0x0 firmware/bin/reterminal-sticky-backgammon-ssd1677.bin
```

Für ein SSD2677-Panel den Dateinamen durch `reterminal-sticky-backgammon-ssd2677.bin`
ersetzen. Das Flashen bei Bedarf mit gedrückter OK-Taste und angeschlossenem
USB-Kabel im ROM-Bootloader starten. Das Image ersetzt die vorhandene Firmware;
vorherige Einstellungen oder Daten sollten gesichert werden.

## Bedienung und Nearby

Im Menü startet **Play** eine Partie gegen einen Computergegner mit den aus
CrossPlay übernommenen Schwierigkeitsstufen Easy, Medium und Hard.
**Nearby** sucht ohne Router auf ESP-NOW-Kanal 1 nach einem CrossPlay-Gerät.
Beide Geräte müssen dieselbe Spiel-ID (`0x0C04`) unterstützen. Die
Backgammon-Regeln und das 53-Byte-Zustandsformat entsprechen CrossPlay; Details
und Lizenzhinweise stehen in [`firmware/THIRD-PARTY-NOTICES.md`](firmware/THIRD-PARTY-NOTICES.md).

Nearby ist hier implementiert, aber noch nicht mit zwei realen Geräten
verifiziert. Die E-Paper-Controller-Initialisierung und Touch-Koordinaten
müssen vor einem produktiven Einsatz auf beiden Sticky-Panelvarianten getestet
werden.

Die GT911-Touchkoordinaten verwenden das Sticky-Profil des CrossPlay-SDKs.
Die Darstellung ist noch keine vollständige Übernahme der CrossPlay-Oberfläche:
Originalschriftarten, Spielstandspeicherung, Statistik und Fortsetzen fehlen.
