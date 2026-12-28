# ReefSweep Servo v0.2.0 – App-Anbindung

Der ESP8266 bleibt auf D2. Die Browseroberfläche und die Datensätze in LittleFS bleiben unverändert. Die Firmware veröffentlicht nach erfolgreichem WLAN-Beitritt zusätzlich zu `_http._tcp` den Dienst `_reefsweep._tcp` auf Port 80. Die Geräte-ID entspricht dem bestehenden Hostnamen `reefsweep-servo-xxxxxx` ohne `.local`. Die IP ist kein Identitätsmerkmal.

Referenz für das Datenformat sind [ReefApi](https://github.com/julian-bauer1/ReefSweep/blob/ff2634599941baacb279f0f9dd29e2c0c5c872f8/apps/reefsweep_flutter/lib/src/api.dart) und die dazugehörigen Dart-Modelle. Die App selbst bleibt unverändert.

## Funktionsumfang

| Pfad unter /api/v1 | Methode | Inhalt |
| --- | --- | --- |
| /device | GET | API-Version 1, Motorart 1, Firmware, Grenzen und Fähigkeiten |
| /live | GET | Sollposition, aktives Profil, Revision, Modus m, Flags f und d = −1 |
| /status | GET | Zustand, Sollwinkel, Geschwindigkeit, Endpausen, WLAN, Uhr, PWM-Freigabe, Profil und freie Heap-Bytes |
| /zones | GET | Aktuelles Profil als 1 bis 4 Abschnitte mit maximal drei Zwischenhalten. Winkel aufsteigend, Pausen in ms, gleiche Geschwindigkeit je Abschnitt |
| /servo/profiles | GET | Beide Profile, Zeitplan, ursprüngliche Haltepunktnummern und Nachtparkposition für eine spätere App-Erweiterung |
| /action | POST | Formular mit cmd und je nach Befehl angle oder seconds |

Alle Antworten sind JSON mit `ok`. Der Fehlerfall enthält `error` und einen HTTP-Fehlerstatus. Der Webserver liefert Sollwerte, keine Positionsmessung. Das Feld `armed` sowie Bit 0 in `f` zeigen an, ob ein Servosignal angefordert ist. Ausgeschaltet und pausiert sind beide STOPPED. Bei deaktiviertem Haltesignal kann auch in Pause `armed=false` gelten.

Native Clients senden `application/x-www-form-urlencoded`. Vor Steuerbefehlen die ID mit /device prüfen. Ein optionaler Parameter `device_id` wird bei Abweichung abgewiesen. Die unveränderte App nutzt dafür einen separaten Geräteabruf. Ein Geräte-ID-Vergleich ist keine Benutzeranmeldung. Die API arbeitet über lokales HTTP ohne Login. Nur in vertrauenswürdigen Netzen einsetzen. Die Steuerbefehle der API akzeptieren keine Browser-Origin-, Referer- oder Sec-Fetch-Site-Header. Der Browser nutzt weiterhin seine eigenen Routen.

| cmd | Eingabe und Wirkung |
| --- | --- |
| start | Automatik starten, fortsetzen oder Fütterung beenden |
| stop | Pausieren und ggf. auf die Uhr wartenden Wiederanlauf abbrechen |
| off | Servosignal abschalten. Die gespeicherte Wiederanlaufoption bleibt erhalten |
| manual | angle von −90 bis +90 Grad, bis zwei Nachkommastellen, z. B. −32.50 mit ASCII-Minus |
| feed | Nur aus AUTO, seconds = 1 bis 1800. App 120 s, Browser 300 s. Ein wiederholtes feed während der Pause beendet sie nicht |

Die Funktionen `profiles` und `schedule` sind für den bisherigen Vier-Profil-Editor als nicht unterstützt markiert. `servo_profiles` und `servo_schedule` kennzeichnen die Servo-Variante. Ältere App-Versionen können eine Zonenbearbeitung anbieten. Der Versuch zu speichern wird mit HTTP 405 abgewiesen. Profil- und Zeitplanänderungen, WLAN-Ersteinrichtung, Kalibrierung und Firmwareupdate erfolgen weiterhin im Browser. Es gibt keine App-Homing- oder Stepper-Diagnose.

## Prüfung und Gerätetest

Die Hosttests prüfen auch unbekannte Befehle, ungültige Winkel, Signal aus, aktivierte Pause, Zeitüberlauf, Profilschaltung und die Zuordnung unsortierter Haltepunkte. Die unveränderten Modelle der Referenz-App wurden mit nativen Testantworten über einen Dart-MockClient geprüft. Die Browserprüfung nutzt den nativen Controller. Der reale ESP-Webserver, WLAN, Android-Discovery und mechanische Bewegung erfordern den Test am Gerät.

1. Ohne Pumpenlast starten. Im USB-Monitor mit 115200 Baud Version und nach WLAN-Verbindung die mDNS-Zeile kontrollieren. Die App und den ESP im gleichen Heimnetz verwenden.
2. Im Browser am Gerätehost /api/v1/device, /api/v1/status und /api/v1/zones prüfen. Die Adresse besteht aus dem angezeigten Hostnamen mit .local oder der WLAN-IP.
3. In der App neu suchen. Wenn die Multicast-Suche fehlschlägt, IP manuell hinzufügen. Bezeichnung, Version und den Sollwinkel vergleichen.
4. Über die App manuell −10,5° anfahren. Start, Pause, Fütterung, Fortsetzen und Aus prüfen. Parallel die Sollposition im Browser beobachten. Für die App-Fütterung 120 Sekunden erwarten.
5. Im Browser drei Haltepunkte mit unterschiedlichen Pausen setzen. Nach Profilwechsel prüfen, ob der Bogen in der App die neuen Grenzen zeigt. Nach WLAN-Neuverbindung darf kein zweiter Geräteeintrag entstehen.
