#include "PairingService.h"

#include "AppState.h"
#include "NetworkConfig.h"
#include "SerialProtocol.h"
#include "DeliveryService.h"
#include "PairingService.h"
#include "TelemetryService.h"
#include "SleepService.h"
#include "MQTTService.h"


#include <ArduinoJson.h>
#include <WiFiClientSecureBearSSL.h>
#include <ESP8266HTTPClient.h>

void processPairCode(const char *line) {
  // Pairing command format: @PAIR:<four digits>
  if (!line || strlen(line) != 10 || strncmp(line, "@PAIR:", 6) != 0) {
    Serial.println("@ESP:PAIR_INVALID");
    return;
  }

  for (uint8_t i = 6; i < 10; i++) {
    if (line[i] < '0' || line[i] > '9') {
      Serial.println("@ESP:PAIR_INVALID");
      return;
    }
  }

  if (WiFi.status() != WL_CONNECTED || !config.registered) {
    Serial.println("@ESP:PAIR_ERROR");
    return;
  }

  StaticJsonDocument<128> doc;
  doc["device_uuid"] = DEVICE_UUID;
  doc["pair_code"] = line + 6;

  String body;
  serializeJson(doc, body);
  Serial.println();

  int statusCode = 0;
  bool requestStarted = postJSON(PAIR_PATH, body, statusCode);

  if (requestStarted && statusCode >= 200 && statusCode < 300) {
    pairingStatusKnown = true;
    devicePaired = true;
    lastPairingStatusPoll = millis();
    hasAttemptedPairingStatusPoll = true;
    Serial.println("@ESP:PAIRED");
    return;
  }

  if (statusCode >= 400 && statusCode < 500) {
    Serial.println("@ESP:PAIR_INVALID");
  } else {
    Serial.println("@ESP:PAIR_ERROR");
  }
}

void updatePairingStatusPolling() {
  if (!config.registered) return;

  const unsigned long now = millis();
  if (hasAttemptedPairingStatusPoll &&
      now - lastPairingStatusPoll < PAIRING_STATUS_POLL_INTERVAL_MS) {
    return;
  }

  lastPairingStatusPoll = now;
  hasAttemptedPairingStatusPoll = true;
  checkPairingStatus();
}

bool checkPairingStatus() {
  if (WiFi.status() != WL_CONNECTED || !config.registered) return false;

  lastPairingStatusPoll = millis();
  hasAttemptedPairingStatusPoll = true;

  BearSSL::WiFiClientSecure client;
  client.setInsecure();
  client.setBufferSizes(1024, 512);
  client.setTimeout(HTTP_READ_TIMEOUT_MS);

  HTTPClient https;
  char path[128];
  snprintf(path, sizeof(path),
           "/api/locker/device/%s/pairing-status", DEVICE_UUID);
  String url = String("https://") + API_HOST + path;

  if (!https.begin(client, url)) return false;
  https.setTimeout(HTTP_READ_TIMEOUT_MS);

  const int statusCode = https.GET();
  if (statusCode < 200 || statusCode >= 300) {
    https.end();
    return false;
  }

  String response = https.getString();
  https.end();

  StaticJsonDocument<256> doc;
  DeserializationError error = deserializeJson(doc, response);
  if (error || !(doc["registered"] | false) || !doc["paired"].is<bool>()) {
    return false;
  }

  const bool newPairedState = doc["paired"].as<bool>();

  pairingStatusKnown = true;
  devicePaired = newPairedState;

  Serial.println(devicePaired ? F("@ESP:PAIRED") : F("@ESP:UNPAIRED"));

  return true;
}

bool registerDevice() {
  if (WiFi.status() != WL_CONNECTED) return false;

  lastRegistrationAttempt = millis();

  StaticJsonDocument<128> doc;
  doc["device_uuid"] = DEVICE_UUID;

  String body;
  serializeJson(doc, body);

  int statusCode = 0;
  bool requestStarted = postJSON(REGISTER_PATH, body, statusCode);

  if (requestStarted && statusCode >= 200 && statusCode < 300) {
    saveRegistered(true);
    sendSerialStatus("REGISTERED");
    return true;
  }

  sendSerialStatus("REGISTER_FAILED");
  return false;
}
