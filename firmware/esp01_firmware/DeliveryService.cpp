#include "DeliveryService.h"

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

void processParcelSubmission(const char *line) {
  // Expected format: @PARCEL:<A|B|C>:<5-20 numeric digits>
  const size_t lineLength = strlen(line);
  if (strncmp(line, "@PARCEL:", 8) != 0 || lineLength < 15 ||
      lineLength > 30 || line[9] != ':') {
    Serial.println("@ESP:INVALID");
    return;
  }

  char courierCode = line[8];
  const char *enteredDigits = line + 10;
  const size_t enteredLength = lineLength - 10;

  if (courierCode != 'A' && courierCode != 'B' && courierCode != 'C') {
    Serial.println("@ESP:INVALID");
    return;
  }

  if (enteredLength < 5 || enteredLength > 20) {
    Serial.println("@ESP:INVALID");
    return;
  }

  for (size_t i = 0; i < enteredLength; i++) {
    if (enteredDigits[i] < '0' || enteredDigits[i] > '9') {
      Serial.println("@ESP:INVALID");
      return;
    }
  }

  if (!pairingStatusKnown) {
    Serial.println("@ESP:ERROR");
    return;
  }

  if (!devicePaired) {
    Serial.println("@ESP:UNPAIRED");
    return;
  }

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("@ESP:ERROR");
    return;
  }

  int matchIndex = hasSuccessfulDeliveryFetch
    ? findMatchingDelivery(courierCode, enteredDigits)
    : -1;

  bool cacheStale = !hasSuccessfulDeliveryFetch ||
    (millis() - lastDeliveryFetch >= DELIVERY_FETCH_INTERVAL_MS);

  if (matchIndex == -1 && cacheStale) {
    if (!fetchPendingDeliveries()) {
      Serial.println("@ESP:ERROR");
      return;
    }

    matchIndex = findMatchingDelivery(courierCode, enteredDigits);
  }

  if (matchIndex == -2) {
    Serial.println("@ESP:ERROR");
    return;
  }

  if (matchIndex < 0) {
    Serial.println(deliveryCacheTruncated ? "@ESP:ERROR" : "@ESP:INVALID");
    return;
  }

  char deliveryId[40];
  strncpy(deliveryId, deliveries[matchIndex].id, sizeof(deliveryId) - 1);
  deliveryId[sizeof(deliveryId) - 1] = '\0';

  if (patchDeliveryReceived(deliveryId)) {
    removeCachedDelivery((uint8_t)matchIndex);
    Serial.println("@ESP:VALID");
  } else {
    Serial.println("@ESP:ERROR");
  }
}

bool courierCodeMatchesType(char courierCode, const char *courierType) {
  if (!courierType) return false;

  if (courierCode == 'A') return strcmp(courierType, "J&T") == 0;
  if (courierCode == 'B') return strcmp(courierType, "SPX") == 0;
  if (courierCode == 'C') return strcmp(courierType, "FLASH") == 0;

  return false;
}

bool parcelDigitsMatch(const char *parcelId, const char *enteredDigits) {
  if (!parcelId || !enteredDigits) return false;

  const size_t parcelLength = strlen(parcelId);
  const size_t enteredLength = strlen(enteredDigits);

  if (enteredLength < 5 || enteredLength > 20 ||
      parcelLength < enteredLength) return false;

  return strcmp(parcelId + parcelLength - enteredLength, enteredDigits) == 0;
}

int findMatchingDelivery(char courierCode, const char *enteredDigits) {
  int foundIndex = -1;

  for (uint8_t i = 0; i < cachedDeliveryCount; i++) {
    if (courierCodeMatchesType(courierCode, deliveries[i].courierType) &&
        parcelDigitsMatch(deliveries[i].parcelId, enteredDigits)) {
      if (foundIndex >= 0) return -2;
      foundIndex = (int)i;
    }
  }

  return foundIndex;
}

void removeCachedDelivery(uint8_t index) {
  if (index >= cachedDeliveryCount) return;

  for (uint8_t i = index; i + 1 < cachedDeliveryCount; i++) {
    deliveries[i] = deliveries[i + 1];
  }

  if (cachedDeliveryCount > 0) {
    cachedDeliveryCount--;
    memset(&deliveries[cachedDeliveryCount], 0, sizeof(CachedDelivery));
  }
}

void updateDeliveryPolling() {
  if (!config.registered) return;

  const unsigned long now = millis();

  if (hasAttemptedDeliveryFetch &&
      now - lastDeliveryFetchAttempt < DELIVERY_FETCH_INTERVAL_MS) {
    return;
  }

  fetchPendingDeliveries();
}

bool fetchPendingDeliveries() {
  if (WiFi.status() != WL_CONNECTED) return false;

  lastDeliveryFetchAttempt = millis();
  hasAttemptedDeliveryFetch = true;

  BearSSL::WiFiClientSecure client;
  client.setInsecure();
  client.setBufferSizes(4096, 512);
  client.setTimeout(HTTP_READ_TIMEOUT_MS);

  HTTPClient https;
  char path[128];
  snprintf(path, sizeof(path), "/api/delivery/device/%s/to-receive", DEVICE_UUID);
  String url = String("https://") + API_HOST + path;

  if (!https.begin(client, url)) {
    return false;
  }

  https.setTimeout(HTTP_READ_TIMEOUT_MS);

  int statusCode = https.GET();
  if (statusCode < 200 || statusCode >= 300) {
    https.end();
    return false;
  }

  String response = https.getString();
  https.end();

  DynamicJsonDocument doc(DELIVERY_JSON_CAPACITY);
  DeserializationError error = deserializeJson(doc, response);
  if (error || !doc["deliveries"].is<JsonArray>()) {
    return false;
  }

  JsonArray array = doc["deliveries"].as<JsonArray>();
  bool truncated = array.size() > MAX_CACHED_DELIVERIES;
  CachedDelivery fresh[MAX_CACHED_DELIVERIES];
  memset(fresh, 0, sizeof(fresh));
  uint8_t freshCount = 0;

  for (JsonObject item : array) {
    if (freshCount >= MAX_CACHED_DELIVERIES) break;

    const char *id = item["id"] | "";
    const char *courier = item["courier_type"] | "";
    const char *parcel = item["parcel_id"] | "";
    const char *status = item["status"] | "";

    if (!id[0] || !courier[0] || !parcel[0]) continue;
    if (status[0] && strcmp(status, "to_receive") != 0) continue;

    strncpy(fresh[freshCount].id, id, sizeof(fresh[freshCount].id) - 1);
    strncpy(fresh[freshCount].courierType, courier,
            sizeof(fresh[freshCount].courierType) - 1);
    const size_t parcelLength = strlen(parcel);
    const size_t parcelCapacity = sizeof(fresh[freshCount].parcelId) - 1;
    const char *parcelStart = parcel;
    if (parcelLength > parcelCapacity) {
      parcelStart = parcel + parcelLength - parcelCapacity;
    }
    strncpy(fresh[freshCount].parcelId, parcelStart, parcelCapacity);
    fresh[freshCount].parcelId[parcelCapacity] = '\0';
    freshCount++;
  }

  memcpy(deliveries, fresh, sizeof(deliveries));
  cachedDeliveryCount = freshCount;
  deliveryCacheTruncated = truncated;
  lastDeliveryFetch = millis();
  hasSuccessfulDeliveryFetch = true;

  return true;
}

bool patchDeliveryReceived(const char *deliveryId) {
  if (WiFi.status() != WL_CONNECTED || !deliveryId || !deliveryId[0]) {
    return false;
  }

  BearSSL::WiFiClientSecure client;
  client.setInsecure();
  client.setBufferSizes(1024, 512);
  client.setTimeout(HTTP_READ_TIMEOUT_MS);

  HTTPClient https;
  char path[180];
  snprintf(path, sizeof(path), "/api/delivery/device/%s/%s/status",
           DEVICE_UUID, deliveryId);
  String url = String("https://") + API_HOST + path;

  if (!https.begin(client, url)) {
    return false;
  }

  https.setTimeout(HTTP_READ_TIMEOUT_MS);
  https.addHeader("Content-Type", "application/json");

  const String body = "{\"status\":\"received\"}";
  int statusCode = https.sendRequest("PATCH", body);
  if (statusCode > 0) {
    lastHttpResponse = https.getString();
  } else {
    lastHttpResponse = https.errorToString(statusCode);
  }

  https.end();

  if (statusCode >= 200 && statusCode < 300) {
    return true;
  }

  return false;
}
