#include "wifi_ctrl.h"

#include <ESPmDNS.h>
#include <WiFi.h>

#include "config.h"
#include "settings.h"

namespace WifiCtrl {

namespace {

uint32_t g_staAttemptMs = 0;
bool g_staConnecting = false;
bool g_apEnabled = false;
uint32_t g_lastHttpMs = 0;
uint32_t g_lastHadClientMs = 0;
uint8_t g_lastClientCount = 0;

bool parseIp(const char* text, IPAddress& out) {
  return out.fromString(text);
}

void startMdns() {
  MDNS.end();
  if (MDNS.begin(MDNS_HOSTNAME)) {
    MDNS.addService("http", "tcp", WEB_PORT);
    Serial.printf("Hostname: http://%s.local/\n", MDNS_HOSTNAME);
  }
}

}  // namespace

void begin(bool startAp) {
  WiFi.persistent(false);
  g_apEnabled = false;
  g_lastHttpMs = millis();
  g_lastHadClientMs = millis();
  g_lastClientCount = 0;

  if (startAp) {
    WiFi.mode(WIFI_AP_STA);
    startAccessPoint();
  } else {
    WiFi.mode(WIFI_STA);
    Serial.println(F("Setup hotspot off (press the button to enable)"));
  }

  applyStation();
}

void noteHttpActivity() {
  g_lastHttpMs = millis();
}

void buttonActivity() {
  if (!g_apEnabled) {
    startAccessPoint();
    return;
  }
  g_lastHttpMs = millis();
  g_lastHadClientMs = millis();
}

void startAccessPoint() {
  if (g_apEnabled) {
    noteHttpActivity();
    return;
  }
  WiFi.mode(WIFI_AP_STA);
  const bool apOk =
      WiFi.softAP(AP_SSID, AP_PASSWORD, AP_CHANNEL, 0, AP_MAX_CLIENTS);
  g_apEnabled = apOk;
  g_lastHttpMs = millis();
  g_lastHadClientMs = millis();
  Serial.printf("Setup hotspot \"%s\" %s  IP %s\n",
                AP_SSID,
                apOk ? "ON" : "FAILED",
                softApIp().c_str());
}

void stopAccessPoint() {
  if (!g_apEnabled) {
    return;
  }
  WiFi.softAPdisconnect(true);
  g_apEnabled = false;
  if (Settings::wifiConst().staEnabled) {
    WiFi.mode(WIFI_STA);
  } else {
    WiFi.mode(WIFI_OFF);
    delay(20);
    WiFi.mode(WIFI_STA);
  }
  Serial.println(F("Setup hotspot OFF"));
}

bool accessPointEnabled() {
  return g_apEnabled;
}

int apClientCount() {
  return g_apEnabled ? static_cast<int>(WiFi.softAPgetStationNum()) : 0;
}

void loop() {
  if (g_staConnecting) {
    const int st = WiFi.status();
    if (st == WL_CONNECTED) {
      g_staConnecting = false;
      Serial.printf("Joined home Wi‑Fi  IP %s  RSSI %d\n",
                    stationIp().c_str(),
                    WiFi.RSSI());
      startMdns();
      configTime(0, 0, "pool.ntp.org", "time.google.com");
    } else if (millis() - g_staAttemptMs >= WIFI_CONNECT_TIMEOUT_MS) {
      g_staConnecting = false;
      Serial.println(F("Home Wi‑Fi connect timeout"));
    }
  }

  if (!g_apEnabled) {
    return;
  }

  const uint8_t clients = WiFi.softAPgetStationNum();
  if (clients > 0) {
    g_lastHadClientMs = millis();
  } else if (g_lastClientCount > 0 && clients == 0) {
    g_lastHadClientMs = millis();
  }
  g_lastClientCount = clients;

  const uint32_t now = millis();
  const bool clientsGoneLong =
      (clients == 0) && (now - g_lastHadClientMs >= AP_IDLE_AFTER_DISCONNECT_MS);
  const bool httpIdleLong = (now - g_lastHttpMs >= AP_IDLE_AFTER_HTTP_MS);

  // Hotspot ends when nobody is connected for 10 min, or when there has been
  // no page/API use for 15 min (even if a phone stays associated).
  if (clientsGoneLong || httpIdleLong) {
    stopAccessPoint();
  }
}

bool applyStation() {
  const WifiSettings& cfg = Settings::wifiConst();
  g_staConnecting = false;

  WiFi.disconnect(false, true);
  delay(50);

  if (!cfg.staEnabled || cfg.ssid[0] == '\0') {
    Serial.println(F("Home Wi‑Fi not configured"));
    return true;
  }

  if (!cfg.useDhcp) {
    IPAddress ip, gateway, subnet, dns;
    if (!parseIp(cfg.ip, ip) || !parseIp(cfg.gateway, gateway) ||
        !parseIp(cfg.subnet, subnet) || !parseIp(cfg.dns, dns)) {
      Serial.println(F("Invalid fixed IP settings"));
      return false;
    }
    if (!WiFi.config(ip, gateway, subnet, dns)) {
      Serial.println(F("WiFi.config failed"));
      return false;
    }
  } else {
    WiFi.config(INADDR_NONE, INADDR_NONE, INADDR_NONE);
  }

  Serial.printf("Joining \"%s\" (%s)...\n",
                cfg.ssid,
                cfg.useDhcp ? "automatic address" : "fixed address");
  WiFi.begin(cfg.ssid, cfg.password);
  g_staAttemptMs = millis();
  g_staConnecting = true;
  return true;
}

void disconnectStation() {
  g_staConnecting = false;
  WiFi.disconnect(false, true);
}

String softApIp() {
  return g_apEnabled ? WiFi.softAPIP().toString() : String();
}

String stationIp() {
  if (WiFi.status() != WL_CONNECTED) {
    return String();
  }
  return WiFi.localIP().toString();
}

bool stationConnected() {
  return WiFi.status() == WL_CONNECTED;
}

int stationStatus() {
  return static_cast<int>(WiFi.status());
}

int stationRssi() {
  return stationConnected() ? WiFi.RSSI() : 0;
}

}  // namespace WifiCtrl
