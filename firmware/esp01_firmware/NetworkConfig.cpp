#include "NetworkConfig.h"

#include "AppState.h"
#include "NetworkConfig.h"
#include "SerialProtocol.h"
#include "DeliveryService.h"
#include "PairingService.h"
#include "TelemetryService.h"
#include "SleepService.h"
#include "MQTTService.h"


#include <EEPROM.h>
#include <ESP8266WebServer.h>

void loadConfig() {
  EEPROM.get(0, config);

  if (strncmp(config.marker, "DRP1", 4) != 0) {
    memset(&config, 0, sizeof(config));
    memcpy(config.marker, "DRP1", 4);
    config.registered = 0;
    EEPROM.put(0, config);
    EEPROM.commit();
  }

  config.ssid[32] = '\0';
  config.password[63] = '\0';
}

void saveCredentials(const String &ssid, const String &password) {
  memset(config.ssid, 0, sizeof(config.ssid));
  memset(config.password, 0, sizeof(config.password));

  ssid.substring(0, 32).toCharArray(config.ssid, sizeof(config.ssid));
  password.substring(0, 63).toCharArray(config.password, sizeof(config.password));

  config.registered = 0;
  EEPROM.put(0, config);
  EEPROM.commit();
}

void saveRegistered(bool value) {
  config.registered = value ? 1 : 0;
  EEPROM.put(0, config);
  EEPROM.commit();
}

bool connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(config.ssid, config.password);

  unsigned long started = millis();
  while (WiFi.status() != WL_CONNECTED &&
         millis() - started < 18000UL) {
    delay(250);
    yield();
  }

  return WiFi.status() == WL_CONNECTED;
}

void startPortal() {
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_SSID, AP_PASSWORD);

  server.on("/", HTTP_GET, handleRoot);
  server.on("/save", HTTP_POST, handleSave);
  server.onNotFound(handleNotFound);
  server.begin();

  portalStarted = true;
}

void handleRoot() {
  String page =
    F("<!doctype html><html><head>"
      "<meta name='viewport' content='width=device-width,initial-scale=1'>"
      "<title>Dropora Setup</title></head>"
      "<body style='font-family:Arial;margin:30px'>"
      "<h2>Dropora Wi-Fi Setup</h2>"
      "<form method='POST' action='/save'>"
      "<label>Wi-Fi name (SSID)</label><br>"
      "<input name='ssid' maxlength='32' required><br><br>"
      "<label>Password</label><br>"
      "<input name='password' type='password' maxlength='63'><br><br>"
      "<button type='submit'>Save and connect</button>"
      "</form></body></html>");

  server.send(200, "text/html", page);
}

void handleSave() {
  String ssid = server.arg("ssid");
  String password = server.arg("password");

  if (ssid.length() == 0 || ssid.length() > 32 ||
      password.length() > 63 ||
      (password.length() > 0 && password.length() < 8)) {
    server.send(400, "text/html",
      "<h3>Invalid Wi-Fi details</h3><a href='/'>Try again</a>");
    return;
  }

  saveCredentials(ssid, password);
  server.send(200, "text/html",
    "<h3>Credentials saved.</h3><p>The ESP is connecting to Wi-Fi. "
    "You can close this page.</p>");

  delay(300);
  if (connectWiFi()) {
    wifiWasConnected = true;
    if (registerDevice()) {
      checkPairingStatus();
    }
  }
}

void handleNotFound() {
  server.send(404, "text/plain", "Not found");
}
