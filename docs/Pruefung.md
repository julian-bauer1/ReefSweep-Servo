# ReefSweep Servo 0.1.0 – Prüfbericht

Stand 28.12.2026. Ziel Wemos D1 mini, ESP8266, Servosignal D2 / GPIO4. Stand für den ersten Gerätetest.

## Automatische Prüfungen

| Prüfung | Ergebnis |
| --- | --- |
| PlatformIO 6.1.19, espressif8266 4.2.1, Arduino 3.1.2, Xtensa GCC 10.3 | Erfolgreich, 31.884 von 81.920 Byte statisches RAM und 402.855 von 1.044.464 Byte Programm-Flash |
| Firmwaredatei | 407.008 Byte. Bootloader-Prüfsumme mit esptool validiert. |
| Webdateien | Aktuelle Dateien einzeln in der BIN gefunden und nach Dekompression bytegenau verglichen |
| ReefSweep-Stresstest | 90.000 Takte in 30 simulierten Minuten, 30 Änderungen im Betrieb, Timerüberlauf |
| Servo-Controller | 0 bis 3 Punkte, unsortierte Eingabe, Hin- und Rückfahrt, eigene Zeiten, minimale Abstände, Endpausen, Tempowechsel während Linksfahrt und Halt bestanden |
| Zeit / Bedienung | Beide Tagesfolgen für alle 1.440 Minuten, Fütterung, Pause, Handbetrieb, Nachtparkposition, Wechsel bei kleinerem Schwenkbereich und Wiederanlauf bestanden |
| Konfiguration | Ungültige Eingaben, doppelte Winkel, Grenzwerte, PWM-Umkehr und Änderung jedes einzelnen Record-Bytes geprüft |
| Zusätzlicher Hostlauf | AddressSanitizer und UndefinedBehaviorSanitizer ohne Befund. LeakSanitizer war in der Testumgebung nicht ausführbar und blieb ausgeschaltet. |
| Browser | Chromium 143 mit 390 × 844, 1440 × 970 und 320 × 660 Pixeln bestanden. Steuerung, Fütterung, Handbetrieb, drei Punkte, Drag, Ablehnung gleicher Winkel, Speichern, Nachtparken, Zeitplan, Diagnose und horizontale Überbreite geprüft. |

Der ESP8266-Core meldet beim Packen zwei Python-Syntaxwarnungen in elf2bin.py. Die Firmware wurde erzeugt. Die Prozentwerte sind Linkerwerte und sagen nichts über den kleinsten freien Heap im Langzeitbetrieb aus. Der native Browseradapter ersetzt den ESP-Webserver, die Uhr und die Peripherie. Der GitHub-Workflow ist vorbereitet und wurde nicht auf GitHub ausgeführt.

SHA-256 der ausgelieferten BIN

```
11cea4a261b64fc577c43e3257ad85a82cb2a73c4bfed8b5c28ef1e9c685dd93
```

## Offener Test am Gerät

1. Ohne Pumpenlast starten. Nach Erstinstallation Servo aus, USB-Ausgabe 115200 Baud, AP und lokale Seite prüfen. Bei vorhandener früherer Servo-Konfiguration zuerst den Wiederanlauf prüfen.
2. D2-Pulsbreiten mit Oszilloskop oder Logikanalysator prüfen. Mitte 1500 µs bei Standardkalibrierung, Signalgrenzen 1000 bis 2000 µs. Reale Winkel und mechanische Reserven am verwendeten Servo messen.
3. Tag auf −60° bis +60° und 3 °/s einstellen. Die Punkte +20° mit 3 s, 0° mit 4 s und −30° mit 5 s absichtlich unsortiert anlegen. Links 1 s, rechts 2 s. Bei Start aus der Mitte zuerst +20°, +60°, +20°, 0°, −30°, −60°, −30°, 0° und +20° erwarten. Die tatsächliche Position wird nicht zurückgelesen.
4. Bei einer Linksfahrt nur das Tempo ändern. Die Richtung muss gleich bleiben. Während eines Zwischenhalts pausieren, dann fortsetzen. Die Restdauer soll erhalten bleiben.
5. WLAN trennen, wieder verbinden und während des Schwenkens die Seite mehrfach öffnen. AP-Abschaltung, mDNS, Wiederverbindung, NTP und Tageswechsel testen. Auch einen Wechsel in der Fütterungspause prüfen.
6. Erst mit ausgeschaltetem Wiederanlauf die Versorgung trennen. Beide Profile, Zeitplan und Kalibrierung nach dem Boot prüfen. Dann optional Wiederanlauf mit und ohne Netzwerk testen.
7. OTA nur bei ausgeschaltetem Signal mit passender BIN und USB-Rückfallmöglichkeit testen. Danach Neustart und gespeicherte Einstellungen kontrollieren.
8. Mehrstündiger Betrieb mit realer Last bleibt offen. Versorgungseinbrüche, Erwärmung, Bewegungsqualität und Reset-Verhalten beobachten.

## Browseransichten aus dem Test

[Handy](Steuerung-Handy.png) · [PC](Steuerung-PC.png) · [Profile](Profile.png) · [Zeitplan](Zeitplan.png)
