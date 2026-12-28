#include "app_api.h"
#include "assets.h"
#include "control.h"
#include "reef/led_pattern.h"
#include "version.h"
#include <Arduino.h>
#include <ESP8266WebServer.h>
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#include <LittleFS.h>
#include <Servo.h>
#include <TZ.h>
#include <Updater.h>
#include <time.h>

namespace {
constexpr int ServoPin = D2;
static_assert(ServoPin == 4, "Use Wemos D1 mini D2");
ESP8266WebServer http(80);
rs::Control ctl;
Servo motor;
char hostname[32], key[17];
bool mounted = false, ap = false, mdns = false, connected = false,
     uploadOK = false, writing = false;
uint32_t generation = 0, joined = 0, boot = 0, retryAt = 0, lastTick = 0,
         lastClock = 0;
int selectedSlot = -1, minuteOfDay = -1, lastPulse = 0;
const char *slots[] = {"/cfg0", "/cfg1"};

bool readSlot(int i, rs::Record &r) {
  File f = LittleFS.open(slots[i], "r");
  return f && f.size() == sizeof(r) &&
         f.read((uint8_t *)&r, sizeof(r)) == sizeof(r) && r.valid();
}
rs::Config restore() {
  auto c = rs::defaults();
  if (mounted)
    for (int i = 0; i < 2; ++i) {
      rs::Record r{};
      if (readSlot(i, r) &&
          (selectedSlot < 0 || int32_t(r.seq - generation) > 0)) {
        c = r.config;
        selectedSlot = i;
        generation = r.seq;
      }
    }
  return c;
}
bool save(const rs::Config &c) {
  if (!mounted)
    return false;
  rs::Record r{}, check{};
  r.config = c;
  r.seal(generation + 1);
  int dest = selectedSlot == 0 ? 1 : 0;
  File f = LittleFS.open(slots[dest], "w");
  if (!f || f.write((uint8_t *)&r, sizeof(r)) != sizeof(r))
    return false;
  f.close();
  if (!readSlot(dest, check) || memcmp(&r, &check, sizeof(r)))
    return false;
  selectedSlot = dest;
  generation = r.seq;
  return true;
}
// Based on ReefSweep src/platform/servo_arduino.cpp, including first-pulse
// attach.
void output() {
  int us = ctl.output() ? ctl.cfg.pwm(ctl.x) : 0;
  if (!us && !motor.attached())
    return;
  if (us < 1000 || us > 2000) {
    if (motor.attached())
      motor.detach();
    pinMode(ServoPin, INPUT);
    lastPulse = 0;
    if (us != 0)
      ctl.action("off", 0, millis());
    return;
  }
  if (!motor.attached()) {
    motor.attach(ServoPin, 1000, 2000, us);
    if (!motor.attached()) {
      ctl.action("off", 0, millis());
      return;
    }
  } else if (lastPulse != us)
    motor.writeMicroseconds(us);
  lastPulse = us;
}
void reply(int status, const char *msg) {
  http.send(status, "text/plain; charset=utf-8", msg);
}
bool allowed() {
  if (http.header("X-Reef") != "servo") {
    reply(403, "Ungültige Anfrage");
    return false;
  }
  return true;
}
void state() {
  static char buf[640];
  ctl.json(buf, sizeof(buf), millis());
  http.sendHeader("Cache-Control", "no-store");
  http.send(200, "application/json", buf);
}
void configure() {
  if (!allowed())
    return;
  rs::Config c;
  if (http.arg("id") !=
      String((unsigned long)rs::crc(&ctl.cfg, sizeof(ctl.cfg)))) {
    reply(409, "Geänderte Konfiguration. Seite neu laden.");
    return;
  }
  if (!c.parse(http.arg("v").c_str())) {
    reply(400, "Winkel, Haltepunkte oder Zeiten prüfen");
    return;
  }
  if (!ctl.accepts(c)) {
    reply(409, "Vor Kalibrierung Servo ausschalten");
    return;
  }
  if (memcmp(&ctl.cfg, &c, sizeof(c))) {
    if (!save(c)) {
      reply(500, "Speichern fehlgeschlagen");
      return;
    }
    ctl.apply(c, millis());
    output();
  }
  state();
}
void action() {
  if (!allowed())
    return;
  String cmd = http.arg("cmd"), v = http.arg("value");
  int n = v.toInt();
  if ((cmd == "manual" && String(n) != v) ||
      !ctl.action(cmd.c_str(), n, millis())) {
    reply(400, "Befehl nicht möglich");
    return;
  }
  output();
  state();
}
void wifiSetup() {
  if (!allowed())
    return;
  String ssid = http.arg("ssid"), pw = http.arg("password");
  if (http.arg("key") != key) {
    reply(403, "Service-Code aus USB-Monitor prüfen");
    return;
  }
  if (!ssid.length() || ssid.length() > 32 || pw.length() < 8 ||
      pw.length() > 63) {
    reply(400, "WLAN-Daten prüfen");
    return;
  }
  reply(200, "WLAN wird verbunden");
  http.client().flush();
  WiFi.persistent(true);
  WiFi.begin(ssid.c_str(), pw.c_str());
  WiFi.persistent(false);
}
void firmwareUpload() {
  auto &part = http.upload();
  if (part.status == UPLOAD_FILE_START) {
    uploadOK = false;
    writing = http.header("X-Service") == key &&
              http.header("X-Reef") == "servo" && ctl.mode == rs::Off &&
              part.name == "firmware";
    if (writing) {
      ctl.action("off", 0, millis());
      output();
      writing =
          Update.begin((ESP.getFreeSketchSpace() - 4096) & 0xfffff000, U_FLASH);
    }
  } else if (writing && part.status == UPLOAD_FILE_WRITE) {
    if (Update.write(part.buf, part.currentSize) != part.currentSize) {
      Update.end(false);
      writing = false;
    }
  } else if (writing && part.status == UPLOAD_FILE_END) {
    uploadOK = Update.end(true);
    writing = false;
  } else if (writing && part.status == UPLOAD_FILE_ABORTED) {
    Update.end(false);
    writing = false;
  }
  yield();
}
template <size_t n>
void asset(const char *type, const uint8_t (&data)[n], bool gzip = true) {
  if (gzip)
    http.sendHeader("Content-Encoding", "gzip");
  http.sendHeader("Cache-Control", "no-cache");
  http.send_P(200, type, (const char *)data, n);
}
void appJson(int code, const char *json) {
  http.sendHeader("Cache-Control", "no-store");
  http.send(code, "application/json; charset=utf-8", json);
}
void appError(int code, const char *reason) {
  // Only internal, constant messages. Do not reflect request data.
  char msg[168];
  snprintf(msg, sizeof(msg), R"({"ok":false,"error":"%s"})", reason);
  appJson(code, msg);
}
void appGet(rs::Endpoint endpoint) {
  static char buf[rs::AppBufferSize];
  const rs::SystemInfo sys{hostname, connected, ESP.getFreeHeap(), millis()};
  if (!rs::appRead(endpoint, ctl, sys, buf, sizeof(buf))) {
    appError(500, "snapshot unavailable");
    return;
  }
  appJson(200, buf);
}
void appCommand() {
  // Native Flutter POSTs are form encoded and send no browser origin.
  if (http.hasHeader("Origin") || http.hasHeader("Sec-Fetch-Site") ||
      http.hasHeader("Referer")) {
    appError(403, "use local web controls");
    return;
  }
  if (!http.header("Content-Type")
           .startsWith("application/x-www-form-urlencoded")) {
    appError(415, "form encoding required");
    return;
  }
  if (http.hasArg("device_id") && http.arg("device_id") != hostname) {
    appError(409, "device_id_mismatch");
    return;
  }
  if (http.args() > 4) {
    appError(400, "too many fields");
    return;
  }
  for (int i = 0; i < http.args(); ++i) {
    const String name = http.argName(i);
    if (name != "cmd" && name != "seconds" && name != "angle" &&
        name != "device_id") {
      appError(400, "unknown field");
      return;
    }
    for (int j = 0; j < i; ++j)
      if (name == http.argName(j)) {
        appError(400, "duplicate field");
        return;
      }
    const String value = http.arg(i);
    if (value.length() > 32 || strlen(value.c_str()) != value.length()) {
      appError(400, "invalid field");
      return;
    }
  }
  const String cmd = http.arg("cmd"), angle = http.arg("angle"),
               seconds = http.arg("seconds");
  const char *error =
      rs::appAction(ctl, millis(), cmd.c_str(),
                    http.hasArg("angle") ? angle.c_str() : nullptr,
                    http.hasArg("seconds") ? seconds.c_str() : nullptr);
  if (error) {
    appError(422, error);
    return;
  }
  output();
  if (ctl.mode == rs::Off && cmd != "off" && cmd != "stop") {
    appError(503, "servo unavailable");
    return;
  }
  appJson(200, R"({"ok":true})");
}
void routes() {
  http.collectHeaders("X-Reef", "X-Service", "Origin", "Sec-Fetch-Site",
                      "Referer", "Content-Type");
  http.on("/api/v1/device", HTTP_GET, [] { appGet(rs::Endpoint::Device); });
  http.on("/api/v1/status", HTTP_GET, [] { appGet(rs::Endpoint::Status); });
  http.on("/api/v1/live", HTTP_GET, [] { appGet(rs::Endpoint::Live); });
  http.on("/api/v1/zones", HTTP_GET, [] { appGet(rs::Endpoint::Zones); });
  http.on("/api/v1/servo/profiles", HTTP_GET,
          [] { appGet(rs::Endpoint::Profiles); });
  http.on("/api/v1/action", HTTP_POST, appCommand);
  http.onNotFound([] {
    if (http.uri().startsWith("/api/v1/")) {
      if (http.method() == HTTP_POST)
        appError(405, "Bitte im Servo-Webinterface einstellen");
      else
        appError(404, "not found");
    } else
      reply(404, "Not found");
  });
  http.on("/", HTTP_GET, [] { asset("text/html; charset=utf-8", Page); });
  http.on("/app.js", HTTP_GET, [] { asset("application/javascript", Script); });
  http.on("/style.css", HTTP_GET, [] { asset("text/css", Style); });
  http.on("/logo.png", HTTP_GET, [] { asset("image/png", Logo, false); });
  http.on("/state", HTTP_GET, state);
  http.on("/config", HTTP_POST, configure);
  http.on("/action", HTTP_POST, action);
  http.on("/wifi", HTTP_POST, wifiSetup);
  http.on("/info", HTTP_GET, [] {
    char buf[280];
    snprintf(buf, sizeof(buf),
             "ReefSweep Servo " RS_VERSION
             " · D2 / GPIO4\n%s.local · %s\nWLAN %s · AP "
             "%s · %u B frei\nSpeicher %s · Laufzeit %lu s",
             hostname, WiFi.localIP().toString().c_str(),
             connected ? "verbunden" : "getrennt", ap ? "aktiv" : "aus",
             ESP.getFreeHeap(), mounted ? "OK" : "Fehler",
             (unsigned long)(millis() / 1000));
    reply(200, buf);
  });
  http.on(
      "/update", HTTP_POST,
      [] {
        if (!uploadOK) {
          reply(400, "Code, BIN-Datei und Servo AUS prüfen");
          return;
        }
        reply(200, "Update abgeschlossen. Neustart …");
        delay(250);
        ESP.restart();
      },
      firmwareUpload);
  http.begin();
}
void network(uint32_t now) {
  bool online = WiFi.status() == WL_CONNECTED;
  if (online != connected) {
    connected = online;
    if (connected) {
      joined = now;
      Serial.println(WiFi.localIP());
    } else if (mdns) {
      MDNS.close();
      mdns = false;
    }
  }
  if (!connected && now - retryAt >= 30000) {
    retryAt = now;
    WiFi.reconnect();
  }
  static uint32_t retryMdns = 0;
  if (connected && !mdns && (!retryMdns || now - retryMdns >= 5000U)) {
    retryMdns = now;
    mdns = MDNS.begin(hostname);
    if (mdns && (!MDNS.addService("http", "tcp", 80) ||
                 !MDNS.addService("reefsweep", "tcp", 80))) {
      MDNS.close();
      mdns = false;
    }
    if (mdns) {
      retryMdns = 0;
      Serial.printf("mDNS _reefsweep._tcp %s.local:80\n", hostname);
    }
  }
  if (mdns)
    MDNS.update();
  if (ap && connected && now - boot >= 600000U) {
    WiFi.softAPdisconnect(true);
    ap = false;
  }
  digitalWrite(LED_BUILTIN,
               (connected ? reef_led_connected_illuminated(now - joined)
                          : (now % 1000 < 150))
                   ? LOW
                   : HIGH);
}
} // namespace
void setup() {
  pinMode(ServoPin, INPUT);
  pinMode(LED_BUILTIN, OUTPUT);
  Serial.begin(115200);
  boot = millis();
  mounted = LittleFS.begin();
  ctl.begin(restore(), boot);
  snprintf(hostname, sizeof(hostname), "reefsweep-servo-%06x", ESP.getChipId());
  WiFi.persistent(false);
  WiFi.mode(WIFI_AP_STA);
  WiFi.hostname(hostname);
  snprintf(key, sizeof(key), "%08x%08x", ESP.random(), ESP.random());
  Serial.printf("\nReefSweep Servo " RS_VERSION
                "\nAP: %s\nAP-Passwort / Service-Code: %s\n",
                hostname, key);
  ap = WiFi.softAP(hostname, key);
  WiFi.begin();
  WiFi.setAutoReconnect(true);
  configTime(TZ_Europe_Berlin, "fritz.box", "pool.ntp.org",
             "time.cloudflare.com");
  routes();
  output();
}
void loop() {
  uint32_t now = millis();
  if (now - lastClock >= 1000) {
    lastClock = now;
    time_t t = time(nullptr);
    struct tm lt{};
    if (t > 1700000000 && localtime_r(&t, &lt))
      minuteOfDay = 60 * lt.tm_hour + lt.tm_min;
  }
  if (now - lastTick >= 20) {
    lastTick = now;
    ctl.tick(now, minuteOfDay);
    output();
  }
  network(now);
  http.handleClient();
  yield();
}
