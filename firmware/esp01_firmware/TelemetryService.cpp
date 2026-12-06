#include "TelemetryService.h"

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

void updateTelemetryRequestPolling() {

  // Do not fetch frontend telemetry requests outside NORMAL mode.
  if (!masterModeKnown || masterMode != MODE_NORMAL) {
    return;
  }

  if (!config.registered) {
    return;
  }

  const unsigned long now = millis();

  if (hasAttemptedTelemetryRequestPoll &&
      now - lastTelemetryRequestPoll <
      TELEMETRY_REQUEST_POLL_INTERVAL_MS) {
    return;
  }

  hasAttemptedTelemetryRequestPoll = true;
  lastTelemetryRequestPoll = now;

  fetchPendingTelemetryRequest();
}

void updateScheduledTelemetry() {

  // Only schedule telemetry when the Master's state is confirmed NORMAL.
  if (!masterModeKnown || masterMode != MODE_NORMAL) {
    return;
  }

  if (!config.registered) {
    return;
  }

  const unsigned long now = millis();

  if (now - lastScheduledTelemetryAt <
      SCHEDULED_TELEMETRY_INTERVAL_MS) {
    return;
  }

  lastScheduledTelemetryAt = now;

  // Request a regular sensor snapshot from the Master.
  Serial.println(F("@ESP:TELEMETRY_TICK"));
}

void dispatchPendingTelemetryRequest() {

  // Only dispatch requests when the Master is confirmed NORMAL.
  if (!masterModeKnown || masterMode != MODE_NORMAL) {
    return;
  }

  if (masterSleeping) {
    return;
  }

  if (!pendingTelemetryRequestId[0] || telemetryRequestDispatched) {
    return;
  }

  Serial.print(F("@ESP:TELEMETRY_REQUEST:"));
  Serial.println(pendingTelemetryRequestId);

  telemetryRequestDispatched = true;
}

bool isValidTelemetryRequestId(const char *requestId) {
  if (!requestId || !requestId[0]) return false;

  const size_t length = strlen(requestId);
  if (length > 19) return false;

  for (size_t i = 0; i < length; i++) {
    if (requestId[i] < '0' || requestId[i] > '9') return false;
  }

  return true;
}

bool fetchPendingTelemetryRequest() {
  if (WiFi.status() != WL_CONNECTED) return false;

  BearSSL::WiFiClientSecure client;
  client.setInsecure();
  client.setBufferSizes(1024, 512);
  client.setTimeout(HTTP_READ_TIMEOUT_MS);

  HTTPClient https;
  char path[160];

  snprintf(
    path,
    sizeof(path),
    "/api/telemetry/device/%s/requests/pending",
    DEVICE_UUID
  );

  String url = String("https://") + API_HOST + path;

  if (!https.begin(client, url)) {
    return false;
  }

  https.setTimeout(HTTP_READ_TIMEOUT_MS);

  const int statusCode = https.GET();

  if (statusCode < 200 || statusCode >= 300) {
    https.end();
    return false;
  }

  String response = https.getString();
  https.end();

  StaticJsonDocument<512> doc;
  DeserializationError error = deserializeJson(doc, response);

  if (error) {
    return false;
  }

  if (doc["request"].isNull()) {
    pendingTelemetryRequestId[0] = '\0';
    telemetryRequestDispatched = false;
    return true;
  }

  if (!doc["request"].is<JsonObject>()) {
    return false;
  }

  JsonObject request = doc["request"].as<JsonObject>();
  String requestId = request["id"].as<String>();

  if (!isValidTelemetryRequestId(requestId.c_str())) {
    return false;
  }

  const bool isNewRequest =
    strcmp(pendingTelemetryRequestId, requestId.c_str()) != 0;

  strncpy(
    pendingTelemetryRequestId,
    requestId.c_str(),
    sizeof(pendingTelemetryRequestId) - 1
  );
  pendingTelemetryRequestId[sizeof(pendingTelemetryRequestId) - 1] = '\0';

  if (isNewRequest) {
    telemetryRequestDispatched = false;
  }

  dispatchPendingTelemetryRequest();

  return true;
}

bool processRawSensorData(const String &payload) {

  StaticJsonDocument<384> incoming;

  DeserializationError error = deserializeJson(incoming, payload);

  if (error || !incoming.is<JsonObject>()) {
    sendSerialStatus("ERR_BAD_RAW_SENSOR_JSON");
    return false;
  }

  if (incoming["raw_ultrasonic_us"].isNull() ||
      incoming["raw_loadcell"].isNull() ||
      incoming["raw_loadcell_offset"].isNull()) {

    sendSerialStatus("ERR_MISSING_RAW_SENSOR_DATA");
    return false;
  }

  if (!incoming["raw_ultrasonic_us"].is<unsigned long>() ||
      !incoming["raw_loadcell"].is<long>() ||
      !incoming["raw_loadcell_offset"].is<long>()) {

    sendSerialStatus("ERR_INVALID_RAW_SENSOR_DATA");
    return false;
  }

  if (!incoming["door_closed"].is<bool>() ||
      !incoming["solenoid_locked"].is<bool>()) {

    sendSerialStatus("ERR_INVALID_SENSOR_STATES");
    return false;
  }

  unsigned long rawUltrasonicUs =
    incoming["raw_ultrasonic_us"].as<unsigned long>();

  long rawLoadcell =
    incoming["raw_loadcell"].as<long>();

  long rawLoadcellOffset =
    incoming["raw_loadcell_offset"].as<long>();

  bool doorClosed =
    incoming["door_closed"].as<bool>();

  bool solenoidLocked =
    incoming["solenoid_locked"].as<bool>();

  float distanceCM =
    ((float)rawUltrasonicUs * 0.0343f) / 2.0f;

  const float BOX_EMPTY_DISTANCE_CM = 27.0f;
  const float BOX_FULL_DISTANCE_CM = 5.0f;

  float fillPercent =
    ((BOX_EMPTY_DISTANCE_CM - distanceCM) /
     (BOX_EMPTY_DISTANCE_CM - BOX_FULL_DISTANCE_CM)) * 100.0f;

  fillPercent = constrain(fillPercent, 0.0f, 100.0f);

  const float CALIBRATION_FACTOR = 264.0f;
  const float WEIGHT_DEDUCTION = 2.0f;

  float objectWeightG =
    (((float)rawLoadcell - (float)rawLoadcellOffset) /
      CALIBRATION_FACTOR) - WEIGHT_DEDUCTION;

  StaticJsonDocument<384> telemetry;

  telemetry["type"] = "telemetry";

  if (!incoming["request_id"].isNull()) {
    telemetry["request_id"] = incoming["request_id"];
  }

  telemetry["box_fill_percent"] = fillPercent;
  telemetry["object_weight_g"] = objectWeightG;
  telemetry["ultrasonic_distance_cm"] = distanceCM;

  telemetry["solenoid_locked"] = solenoidLocked;
  telemetry["door_closed"] = doorClosed;
  telemetry["power_saving"] = false;

  String processedPayload;
  serializeJson(telemetry, processedPayload);

  return postTelemetry(processedPayload);
}

bool postTelemetry(const String &payload) {
  if (!masterModeKnown || masterMode != MODE_NORMAL) {
    return false;
  }

  if (WiFi.status() != WL_CONNECTED) {
    sendSerialStatus("ERR_WIFI_DISCONNECTED");
    return false;
  }

  if (!config.registered && !registerDevice()) {
    sendSerialStatus("ERR_NOT_REGISTERED");
    return false;
  }

  StaticJsonDocument<384> incoming;
  DeserializationError error = deserializeJson(incoming, payload);

  if (error || !incoming.is<JsonObject>()) {
    sendSerialStatus("ERR_BAD_TELEMETRY_JSON");
    return false;
  }

  StaticJsonDocument<512> outgoing;
  outgoing["device_uuid"] = DEVICE_UUID;

  bool isRequestedSnapshot = false;

  if (!incoming["request_id"].isNull()) {
    String requestId = incoming["request_id"].as<String>();

    if (!isValidTelemetryRequestId(requestId.c_str())) {
      sendSerialStatus("ERR_BAD_TELEMETRY_REQUEST_ID");
      return false;
    }

    const unsigned long long numericRequestId =
      strtoull(requestId.c_str(), nullptr, 10);

    if (numericRequestId > 9007199254740991ULL) {
      sendSerialStatus("ERR_TELEMETRY_REQUEST_ID_TOO_LARGE");
      return false;
    }

    if (!pendingTelemetryRequestId[0] ||
        strcmp(requestId.c_str(), pendingTelemetryRequestId) != 0) {
      sendSerialStatus("ERR_TELEMETRY_REQUEST_ID_MISMATCH");
      return false;
    }

    outgoing["request_id"] = numericRequestId;
    isRequestedSnapshot = true;
  }

  JsonObject target = outgoing.createNestedObject("payload");
  target["box_fill_percent"] = incoming["box_fill_percent"] | 0.0;
  target["object_weight_g"] = incoming["object_weight_g"] | 0.0;
  target["ultrasonic_distance_cm"] = incoming["ultrasonic_distance_cm"] | -1.0;
  target["solenoid_locked"] = incoming["solenoid_locked"] | false;
  target["door_closed"] = incoming["door_closed"] | false;
  target["power_saving"] = incoming["power_saving"] | false;

  String body;
  serializeJson(outgoing, body);

  int statusCode = 0;
  bool ok = postJSON(TELEMETRY_PATH, body, statusCode);

  if (ok && statusCode >= 200 && statusCode < 300) {
    if (isRequestedSnapshot) {
      pendingTelemetryRequestId[0] = '\0';
      sendSerialStatus("TELEMETRY_REQUEST_FULFILLED");
    } else {
      sendSerialStatus("TELEMETRY_OK");
    }

    return true;
  }

  Serial.print(F("{\"status\":\"TELEMETRY_FAILED\",\"http_status\":"));
  Serial.print(statusCode);
  Serial.println(F("}"));

  Serial.print(F("Telemetry response: "));
  Serial.println(lastHttpResponse);

  return false;
}

bool postDoorEvent(const String &payload) {
  if (WiFi.status() != WL_CONNECTED) {
    sendSerialStatus("ERR_DOOR_EVENT_WIFI_DISCONNECTED");
    return false;
  }

  if (!config.registered && !registerDevice()) {
    sendSerialStatus("ERR_DOOR_EVENT_NOT_REGISTERED");
    return false;
  }

  StaticJsonDocument<192> incoming;
  DeserializationError error = deserializeJson(incoming, payload);

  if (error || !incoming.is<JsonObject>()) {
    sendSerialStatus("ERR_BAD_DOOR_EVENT_JSON");
    return false;
  }

  const char *eventType = incoming["event_type"] | "";
  const char *method = incoming["method"] | "unknown";

  if (strcmp(eventType, "opened") != 0 && strcmp(eventType, "closed") != 0) {
    sendSerialStatus("ERR_BAD_DOOR_EVENT_TYPE");
    return false;
  }

  if (strcmp(method, "passcode") != 0 &&
      strcmp(method, "remote") != 0 &&
      strcmp(method, "rfid") != 0 &&
      strcmp(method, "courier") != 0 &&
      strcmp(method, "unknown") != 0) {
    sendSerialStatus("ERR_BAD_UNLOCK_METHOD");
    return false;
  }

  StaticJsonDocument<128> outgoing;
  outgoing["event_type"] = eventType;
  outgoing["method"] = method;

  String body;
  serializeJson(outgoing, body);

  char path[120];
  snprintf(path, sizeof(path), "/api/telemetry/device/%s/door-events", DEVICE_UUID);

  int statusCode = 0;
  bool ok = postJSON(path, body, statusCode);

  if (ok && statusCode >= 200 && statusCode < 300) {
    sendSerialStatus("DOOR_EVENT_OK");
    return true;
  }

  Serial.print(F("{\"status\":\"DOOR_EVENT_FAILED\",\"http_status\":"));
  Serial.print(statusCode);
  Serial.println(F("}"));
  return false;
}

bool postJSON(const char *path, const String &body, int &statusCode) {
  BearSSL::WiFiClientSecure client;
  client.setInsecure();
  client.setBufferSizes(1024, 512);
  client.setTimeout(HTTP_READ_TIMEOUT_MS);

  HTTPClient https;
  String url = String("https://") + API_HOST + path;
  lastHttpResponse = "";

  if (!https.begin(client, url)) {
    statusCode = -1;
    lastHttpResponse = "HTTPS begin failed";
    return false;
  }

  https.setTimeout(HTTP_READ_TIMEOUT_MS);
  https.addHeader("Content-Type", "application/json");

  statusCode = https.POST(body);

  if (statusCode > 0) {
    lastHttpResponse = https.getString();
  } else {
    lastHttpResponse = https.errorToString(statusCode);
  }

  https.end();

  return statusCode > 0;
}
