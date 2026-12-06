/*
  DROPORA ESP-01S NETWORK CONTROLLER
  Board: ESP-01S (ESP8266)

  Application coordinator only. Implementation lives in src/ modules.
*/

#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <EEPROM.h>

#include "AppState.h"
#include "NetworkConfig.h"
#include "SerialProtocol.h"
#include "DeliveryService.h"
#include "PairingService.h"
#include "TelemetryService.h"
#include "SleepService.h"
#include "MQTTService.h"

#include "NetworkConfig.h"
#include "SerialProtocol.h"
#include "DeliveryService.h"
#include "PairingService.h"
#include "TelemetryService.h"
#include "SleepService.h"
#include "MQTTService.h"

void setup() {
  Serial.setRxBufferSize(512);
  Serial.begin(9600);

  serialLine.reserve(SERIAL_LINE_MAX);
  lastScheduledTelemetryAt = millis();

  EEPROM.begin(512);
  loadConfig();

  WiFi.persistent(false);
  WiFi.setAutoReconnect(true);
  WiFi.mode(WIFI_STA);

  if (config.ssid[0] && connectWiFi()) {
    wifiWasConnected = true;
    if (registerDevice()) {
      checkPairingStatus();
    }
  } else {
    startPortal();
  }

  setupMQTT();
  sendSerialStatus("ESP_READY");

  Serial.println(F("@ESP:STATUS?"));
  lastStatusQuery = millis();
}

void loop() {
  processSerial();

  if (portalStarted) {
    server.handleClient();
  }

  if (!masterModeKnown &&
      millis() - lastStatusQuery >= STATUS_QUERY_RETRY_MS) {
    lastStatusQuery = millis();
    Serial.println(F("@ESP:STATUS?"));
  }

  if (WiFi.status() == WL_CONNECTED) {
    if (!wifiWasConnected) {
      wifiWasConnected = true;
      if (registerDevice()) {
        checkPairingStatus();
      }
    }

    if (!config.registered &&
        millis() - lastRegistrationAttempt >= REGISTRATION_RETRY_MS) {
      if (registerDevice()) {
        checkPairingStatus();
      }
    }

    // Backend communication.
    updateSleepEventLogging();
    updatePairingStatusPolling();
    updateDeliveryPolling();
    updateTelemetryRequestPolling();
    updateScheduledTelemetry();
    dispatchPendingTelemetryRequest();

    // MQTT and maintenance stream.
    updateMQTT();
    publishMaintenanceStream();
  } else {
    wifiWasConnected = false;

    if (config.ssid[0] &&
        millis() - lastWiFiAttempt >= WIFI_RETRY_MS) {
      lastWiFiAttempt = millis();
      WiFi.begin(config.ssid, config.password);
    }
  }

  yield();
}
