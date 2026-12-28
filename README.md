# ReefSweep Servo 0.2.0

[App-Anbindung, API und Gerätetest](docs/API-v0.2.0.md) · [Patch, Tag, Push und Build](#git-bash)

Eigenständige Servo-Firmware für den **Wemos D1 mini (ESP8266, 4 MB)** mit lokaler Weboberfläche. Erster Prüfstand für einen Positionsservo. Das Gerät startet ab Werk mit ausgeschaltetem Steuersignal. Ein Schrittmotor oder ein kontinuierlich drehender Servo ist ungeeignet.

![Steuerung am PC](docs/Steuerung-PC.png)

## Erstinbetriebnahme

1. Für den ersten Test Pumpe und Hebel abnehmen. Nur den vorgesehenen Servo-Wemos anschließen. Die Firmware ersetzt das bisherige Programm, alte EEPROM-Profile werden nicht importiert. Die LittleFS-Partition kann beim ersten Start formatiert werden.
2. Servosignal an **D2 / GPIO4**, Masse an **G**. Wemos über USB oder seinen 5-V-Eingang versorgen. Servoversorgung passend zum Servo direkt vom Netzteil abzweigen und Masse verbinden. Prüfen, ob der Servo den 3,3-V-Signalpegel akzeptiert. D3 und D4 bleiben extern frei.
3. Im entpackten Projektordner mit Git Bash die Ports auflisten und den richtigen auswählen. COM5 ist ein Beispiel. Der serielle Monitor muss beim Flashen geschlossen sein.

```bash
bash scripts/pio.sh device list
bash scripts/pio.sh run -e d1_mini -t upload --upload-port COM5 && bash scripts/pio.sh device monitor -p COM5 -b 115200
```

Der PlatformIO-Build bettet die Webdateien automatisch ein. Es gibt keinen zusätzlichen Dateisystem-Upload. Alternativ die fertige BIN mit einem geeigneten ESP8266-Flasher an Offset 0x0 schreiben. Die aktuelle BIN entsteht unter `.pio/build/d1_mini/firmware.bin`. Eine ältere BIN im Ordner `release/` aus dem ursprünglichen ZIP wird durch einen Patch nicht aktualisiert.

4. Bei geöffnetem Monitor einmal RST drücken. Die Zeile **AP-Passwort / Service-Code** enthält den je Neustart neu erzeugten Code. Mit dem WLAN `reefsweep-servo-xxxxxx` verbinden und [192.168.4.1](http://192.168.4.1/) aufrufen. Bei fehlendem Internet im Geräte-WLAN bleiben.
5. Unter **Zahnrad → Service & Diagnose** den Code und unter **WLAN einrichten** das eigene 2,4-GHz-WLAN eingeben. Im Heimnetz die im Monitor ausgegebene IP oder den individuellen Namen mit `.local` verwenden. Der Geräte-AP schaltet sich ab, sobald WLAN verbunden ist und seit Start mindestens zehn Minuten vergangen sind. Ohne erfolgreiche Verbindung bleibt er aktiv. Bei Bedarf Neustart und neuen Code ablesen.
6. In **Manuell** zuerst 0°, dann kleine Schritte um die Mitte prüfen. Vor Kalibrieränderungen **Servo ausschalten**. Unter Einstellungen lassen sich Minimum, Mitte, Maximum und Invertierung festlegen. Die Grenzen gelten für alle Betriebsarten. Der Bereich 1000–2000 µs ist eine feste Obergrenze des Treibers. Die tatsächliche Auslenkung hängt vom Servo ab. Bei mechanischer Begrenzung Impulsbereich verkleinern. Erst nach Tests ohne Last montieren.

## Bedienung

- **Steuerung** zeigt den Sollwinkel. Es gibt keinen Positionssensor. Türkise Griffe ändern die Enden, gelbe Griffe verschieben die Haltepunkte. Schnelländerungen erst mit Speichern übernehmen. Im Handbetrieb gilt der kalibrierte Bereich von −90° bis +90°, auch außerhalb des engeren Automatikbereichs.
- **Profile** speichert Tag und Nacht getrennt. Das Speichern eines inaktiven Profils aktiviert es nicht. „Dauerhaft wählen“ deaktiviert den Zeitplan und wählt das Profil. Im Handbetrieb und in Pause erfolgt die Übernahme beim nächsten Automatikstart.
- **Haltepunkte** lassen sich hinzufügen, ziehen, numerisch ändern oder mit × entfernen. Je Profil sind null bis drei Punkte mit je 1–120 s Pause möglich. Der Abstand untereinander und zu den Enden beträgt mindestens 1°. Die Eingabereihenfolge spielt keine Rolle. Beim Überfahren wird in beiden Richtungen angehalten. Bei Start direkt auf einem Punkt zählt erst die nächste Anfahrt. Die Endpausen sind links und rechts getrennt von 0 bis 120 s wählbar. Geschwindigkeit 0,2–30 °/s, Beschleunigung 1–100 °/s².
- **Pause** hält die Position und die verbleibende Haltezeit. Die Fütterungspause endet nach fünf Minuten oder auf Tastendruck. „Servo ausschalten“ beendet das Signal bis zum nächsten Start oder manuellen Fahrbefehl. Die Option „Signal in Pause und Parkposition aus“ wirkt auf Bedienpause, Fütterung und erreichte Nachtparkposition. An Zwischenhalten und Umkehrpunkten bleibt das Signal aktiv.
- **Zeitplan** ist anfangs aus. Die Umschaltung erfolgt täglich nach lokaler Zeit in Deutschland. Griffe rasten alle 15 Minuten ein, Zeitfelder sind minutengenau. Der Tag beginnt standardmäßig um 08:00, die Nacht um 20:00. Nachts kann eine feste Parkposition gewählt werden. Ohne gültige Zeit gilt beim manuellen Start das Ersatzprofil. Bei eingeschaltetem automatischem Wiederanlauf und Zeitplan wartet der Start auf gültige Zeit. Ohne Zeitplan läuft bei freigegebenem Wiederanlauf das gewählte Profil an. Ein Neustart mit Wiederanlauf kann auch nach vorherigem Ausschalten Bewegung auslösen.
- **Firmwareupdate** erfordert ausgeschaltetes Servosignal und den aktuellen Service-Code. Nur passende BIN laden. Es gibt keine Signatur- oder Modellprüfung. Der Webserver nutzt lokales HTTP. Bewegungsbefehle und Profiländerungen sind im erreichbaren Netz ohne Login möglich. Nur im vertrauenswürdigen Netz betreiben und keinen Internetzugriff auf Port 80 einrichten.

## Projekt und Tests

Die Basis ist [ReefSweep ff26345](https://github.com/julian-bauer1/ReefSweep/tree/ff2634599941baacb279f0f9dd29e2c0c5c872f8). Übernommen wurden der C-Bewegungsplaner mit Zonenpausen, LED-Muster, Stresstest, Git-Bash-Wrapper und Logo. Die D2-Pulsausgabe basiert auf dem dortigen Servo-Treiber. Steuerung, Konfigurationsformat, Speicherung und Browseroberfläche sind für zwei Profile und drei Haltepunkte ausgelegt. Keine Flutter- oder TMC-Abhängigkeit. Die Webdateien liegen unter `web/`, die Geräteanbindung in `src/main.cpp`, der auf dem Host ausführbare Teil in `src/control.cpp`.

```bash
bash scripts/pio.sh run -e d1_mini
python scripts/check_bin.py
```

Unter Linux mit GCC, Python, Node und Playwright können die automatischen Tests erneut ausgeführt werden.

```bash
bash scripts/test.sh
python -m pip install playwright
python -m playwright install chromium
python tests/browser.py
```

Die Browserprüfung nutzt den nativen C++-Controller über eine Testbrücke. Der HTTP-Transport und die Hardware sind simuliert. Der [Prüfbericht zu v0.1.0](docs/Pruefung.md) dokumentiert den Ausgangsstand. Für die neue Schnittstelle siehe [API und Gerätetest](docs/API-v0.2.0.md).

## Git Bash

Die Patches sind Git-Mailboxen mit einzelnen Commits. Für v0.2.0 auf dem gepushten Stand f810308 von main im Projektordner ausführen.

```bash
git am "$HOME/Downloads/ReefSweep-Servo-v0.1.0-auf-v0.2.0.patch" && bash scripts/release.sh COM5
```

Für spätere Patches ab installiertem v0.2.0 kann der Patch als zweites Argument an das Skript übergeben werden.

```bash
bash scripts/release.sh COM5 "$HOME/Downloads/NAME-DES-NEUEN-PATCHES.patch"
```

Das Skript liest die Version aus `src/version.h`, erzeugt einen annotierten Tag und pusht main und den Tag atomar an origin. Der Build startet nach erfolgreichem Push. Danach folgen Portliste, Upload und bei Erfolg der Monitor. `--build-only` anstelle von COM5 führt Push und Build ohne Gerätezugriff aus.

Wenn nur Upload oder Build fehlschlagen, die Commits und den Tag stehen lassen. Bei „Zugriff verweigert“ alle Programme schließen, die COM5 belegen. Ein laufender PlatformIO-Monitor endet mit Strg+C. Anschließend ohne erneutes git am fortsetzen.

```bash
bash scripts/release.sh COM5
```

Die Portliste prüft, ob der Port vorhanden ist. Eine Belegung durch andere Programme zeigt sich ggf. erst beim Öffnen. Bei einem Konflikt mit einer bestehenden Versionsmarke bricht das Skript ab. Es überschreibt keine Tags und führt keinen Force-Push aus.
