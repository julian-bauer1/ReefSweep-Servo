// Included inside main.cpp's anonymous namespace. The Arduino HTTP handlers
// enqueue the change so the response can leave before the AP changes channels.
char apName[32];
WiFiEventHandler lostHandler, linkHandler, dhcpHandler;
String target, secret;
bool queued = false, linked = false, dhcpFailed = false, confirmed = false;
uint32_t started = 0;
unsigned reason = 0;
const char *failure = "";
bool pending() { return queued || trialNetwork; }
bool viaStation() {
  return WiFi.status() == WL_CONNECTED &&
         http.client().localIP() == WiFi.localIP() && !viaSetupAP();
}
bool setupInterface() { return viaSetupAP() || viaStation(); }
void observeWifi() {
  lostHandler = WiFi.onStationModeDisconnected(
      [](const WiFiEventStationModeDisconnected &e) {
        linked = false;
        if (trialNetwork && e.reason != 8)
          reason = e.reason;
        Serial.printf("[WiFi] disconnected reason=%u (%s) t=%lu ms\n",
                      unsigned(e.reason), rs::failure(e.reason, false),
                      millis());
      });
  linkHandler =
      WiFi.onStationModeConnected([](const WiFiEventStationModeConnected &e) {
        linked = true;
        Serial.printf("[WiFi] associated channel=%u, waiting for DHCP\n",
                      unsigned(e.channel));
      });
  dhcpHandler = WiFi.onStationModeDHCPTimeout([]() {
    dhcpFailed = true;
    Serial.println("[WiFi] DHCP timeout");
  });
}
void wifiStatus() {
  if (!setupInterface())
    return appError(403, "wrong interface");
  bool online = connected && viaStation();
  if (viaSetupAP())
    online = connected;
  const String ip = online ? WiFi.localIP().toString() : String("0.0.0.0");
  const String name = online ? WiFi.SSID() : (pending() ? target : String());
  const char *phase = queued         ? "queued"
                      : trialNetwork ? "connecting"
                      : *failure     ? "failed"
                      : online       ? "connected"
                                     : "idle";
  rs::WifiSnapshot s{hostname,
                     apName,
                     ip.c_str(),
                     name.c_str(),
                     phase,
                     failure,
                     ap,
                     viaSetupAP(),
                     online,
                     pending(),
                     setupWindow.remaining(millis()),
                     reason};
  auto &buf = snapshot;
  if (!s.write(buf, sizeof(buf)))
    return appError(500, "status overflow");
  appJson(200, buf);
}
bool validAppForm() {
  return !http.hasHeader("Origin") && !http.hasHeader("Referer") &&
         !http.hasHeader("Sec-Fetch-Site") &&
         http.header("Content-Type")
             .startsWith("application/x-www-form-urlencoded") &&
         http.arg("device_id") == hostname;
}
void confirmWifi() {
  if (!viaStation() || !validAppForm() || pending() || *failure)
    return appError(403, "confirmation rejected");
  confirmed = ap;
  appJson(200, R"({"ok":true})");
}
void wifiSetup(bool native) {
  const bool setup = viaSetupAP();
  if (native && (!setup || !validAppForm()))
    return appError(403, "setup AP and matching device_id required");
  if (setup) {
    if (!setupWindow.acceptsCredentials(millis()) ||
        WiFi.status() == WL_CONNECTED ||
        (!native && http.header("X-Reef") != "setup"))
      return appError(403, "Einrichtung nicht verfügbar");
  } else {
    if (!allowed())
      return;
    if (http.arg("key") != key)
      return reply(403, "Service-Code aus USB-Monitor prüfen");
  }
  if (pending() || WiFi.scanComplete() == WIFI_SCAN_RUNNING)
    return appError(409, "WLAN-Suche oder Verbindung läuft noch");
  String ssid = http.arg("ssid"), pw = http.arg("password");
  bool valid =
      (setup && pw.isEmpty()) || (pw.length() >= 8 && pw.length() <= 64);
  if (pw.length() == 64)
    for (char c : pw)
      if (!isxdigit((unsigned char)c))
        valid = false;
  if (!http.hasArg("password") || !ssid.length() || ssid.length() > 32 ||
      !valid || strlen(ssid.c_str()) != ssid.length() ||
      strlen(pw.c_str()) != pw.length())
    return appError(400, "Netzwerkname und Heim-WLAN-Passwort prüfen");
  target = ssid;
  secret = pw;
  reason = 0;
  failure = "";
  queued = true;
  started = millis();
  appJson(202, R"({"ok":true})");
}
void scanWifi() {
  if (!viaSetupAP())
    return appError(403, "setup AP only");
  if (pending() || connected)
    return appJson(200, R"({"ok":true,"paused":true,"networks":[]})");
  int n = WiFi.scanComplete();
  if (n != WIFI_SCAN_RUNNING &&
      (http.arg("refresh") == "1" || n == WIFI_SCAN_FAILED)) {
    n = WiFi.scanNetworks(true);
    Serial.printf("[WiFi] scan start=%d\n", n);
  }
  if (n == WIFI_SCAN_RUNNING)
    return appJson(200, R"({"ok":true,"scanning":true,"networks":[]})");
  if (n < 0)
    return appError(503, "Scan fehlgeschlagen");
  // Keep the strongest access point per SSID and encryption type.
  struct Entry {
    int index, rssi, count;
    bool open;
  };
  Entry list[24];
  int used = 0;
  for (int i = 0; i < n; ++i) {
    String ssid = WiFi.SSID(i);
    if (!ssid.length())
      continue;
    bool open = WiFi.encryptionType(i) == ENC_TYPE_NONE;
    int rssi = WiFi.RSSI(i), j = 0;
    while (j < used &&
           (list[j].open != open || WiFi.SSID(list[j].index) != ssid))
      ++j;
    if (j == used) {
      if (used < 24)
        ++used;
      else {
        if (rssi <= list[23].rssi)
          continue;
        j = 23;
      }
      list[j] = {i, rssi, 1, open};
    } else {
      ++list[j].count;
      if (rssi <= list[j].rssi)
        continue;
      list[j].index = i;
      list[j].rssi = rssi;
    }
    while (j > 0 && list[j].rssi > list[j - 1].rssi) {
      std::swap(list[j - 1], list[j]);
      --j;
    }
  }
  String json;
  if (!json.reserve(3072))
    return appError(503, "not enough memory");
  json = R"({"ok":true,"scanning":false,"networks":[)";
  bool comma = false;
  for (int i = 0; i < used; ++i) {
    const auto &e = list[i];
    char name[193], row[288];
    if (!rs::quoteSSID(WiFi.SSID(e.index).c_str(), name))
      continue;
    snprintf(row, sizeof(row),
             R"(%s{"ssid":"%s","open":%s,"rssi":%d,"aps":%d})",
             comma ? "," : "", name, rs::flag(e.open), e.rssi, e.count);
    if (json.length() + strlen(row) > 3068)
      break;
    json += row;
    comma = true;
  }
  json += "]}";
  Serial.printf("[WiFi] scan: %d APs, %d networks\n", n, used);
  appJson(200, json.c_str());
}
bool saveStation() {
  station_config cfg{}, saved{};
  if (!wifi_station_get_config(&cfg))
    return false;
  if (!wifi_station_get_config_default(&saved) ||
      memcmp(cfg.ssid, saved.ssid, 32) ||
      memcmp(cfg.password, saved.password, 64) || saved.bssid_set) {
    if (!wifi_station_set_config(&cfg) ||
        !wifi_station_get_config_default(&saved))
      return false;
  }
  return !memcmp(cfg.ssid, saved.ssid, 32) &&
         !memcmp(cfg.password, saved.password, 64);
}
void restoreStation() {
  station_config saved{};
  if (wifi_station_get_config_default(&saved)) {
    wifi_station_set_config_current(&saved);
    WiFi.setAutoReconnect(true);
    if (saved.ssid[0])
      WiFi.begin();
  }
}
void provision(uint32_t now) {
  if (queued && now - started >= 450) {
    WiFi.scanDelete();
    WiFi.setAutoReconnect(false);
    WiFi.disconnect(false, false);
    queued = false;
    trialNetwork = true;
    linked = dhcpFailed = false;
    started = now;
    Serial.printf("[WiFi] join start, SSID bytes=%u\n",
                  unsigned(target.length()));
    WiFi.begin(target.c_str(), secret.c_str());
    secret.clear();
    return;
  }
  if (!trialNetwork)
    return;
  if (WiFi.status() == WL_CONNECTED && WiFi.SSID() == target &&
      WiFi.localIP() != IPAddress(0, 0, 0, 0)) {
    if (!saveStation())
      failure = "save_failed";
    else {
      reason = 0;
      WiFi.setAutoReconnect(true);
      Serial.printf("[WiFi] saved, IP=%s RSSI=%d dBm\n",
                    WiFi.localIP().toString().c_str(), int(WiFi.RSSI()));
    }
  } else if (now - started >= 20000U) {
    failure = rs::failure(reason, linked || dhcpFailed);
  } else
    return;
  trialNetwork = false;
  target.clear();
  if (*failure) {
    Serial.printf("[WiFi] join failed: %s reason=%u status=%d\n", failure,
                  reason, int(WiFi.status()));
    WiFi.disconnect(false, false);
    station_config saved{};
    if (!ap)
      restoreStation();
    else if (wifi_station_get_config_default(&saved))
      wifi_station_set_config_current(&saved);
  }
}
