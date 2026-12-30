# Sticky Backgammon

Eigenständige Backgammon-Firmware für das Seeed Studio reTerminal Sticky
(ESP32-S3, 800 × 480 E-Paper und GT911-Touchscreen). Das Solospiel läuft ohne
CrossPlay-Installation.

## Firmware bauen

Benötigt werden Python 3 und PlatformIO Core 6.2 oder neuer. PlatformIO lädt
beim ersten Build die ESP32-Toolchain und das Arduino-Framework herunter.

```sh
python3 -m pip install platformio
./firmware/tests/run.sh
./firmware/build.sh
```

Die Tests simulieren auch eine vollständige Solopartie mit der tatsächlichen
Firmware-Eingabe und dem Bildschirmpuffer. Touchsensor und E-Paper sind
dabei nachgebildet; ein Gerätetest bleibt erforderlich.

Das Build-Skript erstellt das vollständige Flash-Image
`firmware/bin/sticky_backgammon.bin`. Der GitHub-Actions-Build stellt es
zusätzlich als Workflow-Artefakt bereit.

## Flashen

Das vollständige Image enthält Bootloader, Partitionstabelle und Anwendung.
Mit `esptool` und dem passenden seriellen Port schreiben:

```sh
esptool.py --chip esp32s3 -p PORT -b 460800 \
  --before default_reset --after hard_reset \
  write_flash --flash_mode dio --flash_size 32MB --flash_freq 80m \
  0x0 firmware/bin/sticky_backgammon.bin
```

Das Flashen bei Bedarf mit gedrückter OK-Taste und angeschlossenem USB-Kabel
im ROM-Bootloader starten. Das Image ersetzt die vorhandene Firmware;
vorherige Einstellungen oder Daten sollten gesichert werden.

## Bedienung

Im Menü startet **Play** eine Partie gegen einen Computergegner mit den aus
CrossPlay übernommenen Schwierigkeitsstufen Easy, Medium und Hard. Ein laufendes
Spiel wird im internen Flash gespeichert und kann nach einer Unterbrechung oder
einem Neustart über **Continue Game** fortgesetzt werden. Ein neues Spiel
ersetzt den bisherigen Spielstand. Bei einem Speicherfehler erscheint
**SAVE FAILED**.

Zu Beginn zeigt das Spielfeld die beiden Eröffnungswürfel für Weiß (Spieler)
und Schwarz (Computer). Der höhere Wurf beginnt mit diesen beiden Augen.

Easy entspricht der bisherigen mittleren, Medium der bisherigen schweren KI.
Hard verwendet im kontaktfreien Ausspielen eine zusätzliche Bewertung der
folgenden Würfelmöglichkeiten. Beim Laden älterer Spielstände werden deren
Schwierigkeitsstufen entsprechend angepasst.

**Stats** zeigt Siege, Niederlagen und die erreichten Punkte für Spieler und
Computer; **Reset** setzt sie nach Bestätigung zurück. Ohne Verdopplungswürfel
zählt ein einfacher Sieg 1 Punkt, Gammon 2 und Backgammon 3 Punkte.
Beim Start und nach höchstens 40 schnellen Aktualisierungen erfolgt ein
vollständiger Display-Refresh; unveränderte Bilder werden nicht neu übertragen.
Die schnellen Aktualisierungen verwenden weiterhin das gesamte Bild als
Vergleichsbasis; Ghosting und die geeignete Häufigkeit müssen am Gerät geprüft werden.

Ein kurzer Druck auf die obere AI/OK-Taste versetzt das Gerät in den
stromsparenden Schlafmodus und zeigt `docs/images/orb.bmp`. Zum Aufwecken
dieselbe Taste mindestens etwa zwei Sekunden gedrückt halten. Danach lässt
sich eine unterbrochene Partie über **Continue Game** fortsetzen. Kann der
Spielstand nicht gespeichert werden, bleibt das Gerät eingeschaltet.
Der Akkustand erscheint unten im Startmenü; `--` bedeutet, dass der
Ladestandssensor nicht ausgelesen werden konnte.

Die GT911-Touchkoordinaten sind an die Darstellung dieser Firmware angepasst
und müssen auf dem Gerät überprüft werden. Ein Wischen vom linken Rand nach
rechts führt zum Startmenü.
Die Darstellung ist noch keine vollständige Übernahme der CrossPlay-Oberfläche.
