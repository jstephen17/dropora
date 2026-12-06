#include "SleepService.h"

#include "AppState.h"
#include "NetworkConfig.h"
#include "SerialProtocol.h"
#include "DeliveryService.h"
#include "PairingService.h"
#include "TelemetryService.h"
#include "SleepService.h"
#include "MQTTService.h"


#include <ArduinoJson.h>

bool isValidSleepEventId(const char *eventId) {
  if (!eventId || !eventId[0]) return false;

  size_t length = strlen(eventId);

  if (length > 20) return false;

  for (size_t i = 0; i < length; i++) {
    if (eventId[i] < '0' || eventId[i] > '9') {
      return false;
    }
  }

  return true;
}

void triggerSleepStart() {
  if (!masterSleeping) {
    masterSleeping = true;
    sleepStartPending = true;
    sleepWakePending = false;
    activeSleepEventId[0] = '\0';

    if (WiFi.status() == WL_CONNECTED) {
      startSleepEvent();
    }
  }
}

void triggerSleepWake() {
  if (masterSleeping || sleepStartPending || activeSleepEventId[0]) {
    masterSleeping = false;
    sleepWakePending = true;

    if (WiFi.status() == WL_CONNECTED && activeSleepEventId[0]) {
      completeSleepEvent();
    }
  }
}

bool startSleepEvent() {

  if (WiFi.status() != WL_CONNECTED) {
    return false;
  }

  if (!sleepStartPending) {
    return true;
  }

  char path[160];

  snprintf(
    path,
    sizeof(path),
    "/api/telemetry/device/%s/sleep-events/start",
    DEVICE_UUID
  );

  int statusCode = 0;

  bool requestStarted = postJSON(path, "{}", statusCode);
  lastSleepEventRetry = millis();

  if (!requestStarted || statusCode < 200 || statusCode >= 300) {

    Serial.print(F("{\"status\":\"SLEEP_EVENT_START_FAILED\",\"http_status\":"));
    Serial.print(statusCode);
    Serial.println(F("}"));

    return false;
  }

  // Extract event.id from the backend response.
  StaticJsonDocument<512> responseDoc;

  DeserializationError error =
    deserializeJson(responseDoc, lastHttpResponse);

  if (error || responseDoc["event"]["id"].isNull()) {

    Serial.println(F("{\"status\":\"SLEEP_EVENT_INVALID_RESPONSE\"}"));

    return false;
  }

  serializeJson(
    responseDoc["event"]["id"],
    activeSleepEventId,
    sizeof(activeSleepEventId)
  );

  if (!isValidSleepEventId(activeSleepEventId)) {

    activeSleepEventId[0] = '\0';

    Serial.println(F("{\"status\":\"SLEEP_EVENT_INVALID_ID\"}"));

    return false;
  }

  sleepStartPending = false;

  Serial.print(F("{\"status\":\"SLEEP_EVENT_STARTED\",\"event_id\":"));
  Serial.print(activeSleepEventId);
  Serial.println(F("}"));

  // If the Master already woke up before startSleepEvent succeeded, complete it now.
  if (sleepWakePending) {
    completeSleepEvent();
  }

  return true;
}

bool completeSleepEvent() {

  if (WiFi.status() != WL_CONNECTED) {
    return false;
  }

  // We cannot complete an event until we have its backend ID.
  if (!isValidSleepEventId(activeSleepEventId)) {
    return false;
  }

  if (!sleepWakePending) {
    return true;
  }

  char path[160];

  snprintf(
    path,
    sizeof(path),
    "/api/telemetry/device/%s/sleep-events/wake",
    DEVICE_UUID
  );

  char body[64];

  snprintf(
    body,
    sizeof(body),
    "{\"event_id\":%s}",
    activeSleepEventId
  );

  int statusCode = 0;

  bool requestStarted = postJSON(path, String(body), statusCode);
  lastSleepEventRetry = millis();

  if (!requestStarted || statusCode < 200 || statusCode >= 300) {

    Serial.print(F("{\"status\":\"SLEEP_EVENT_WAKE_FAILED\",\"http_status\":"));
    Serial.print(statusCode);
    Serial.println(F("}"));

    return false;
  }

  // Backend confirmed the event was completed.
  Serial.print(F("{\"status\":\"SLEEP_EVENT_COMPLETED\",\"event_id\":"));
  Serial.print(activeSleepEventId);
  Serial.println(F("}"));

  activeSleepEventId[0] = '\0';

  sleepWakePending = false;
  sleepStartPending = false;

  return true;
}

void updateSleepEventLogging() {

  if (!sleepStartPending && !sleepWakePending) {
    return;
  }

  const unsigned long now = millis();

  if (now - lastSleepEventRetry < SLEEP_EVENT_RETRY_INTERVAL_MS) {
    return;
  }

  // Retry starting the event if necessary.
  if (sleepStartPending) {
    startSleepEvent();
  }

  // If the Master already woke up, complete the event once its ID is available.
  if (sleepWakePending && activeSleepEventId[0]) {
    completeSleepEvent();
  }
}

void updateMasterMode(OperatingMode newMode) {

  if (newMode >= MODE_COUNT) {
    return;
  }

  bool modeChanged =
    !masterModeKnown || masterMode != newMode;

  OperatingMode previousMode = masterMode;

  masterMode = newMode;
  masterModeKnown = true;

  if (!modeChanged) {
    return;
  }

  switch (masterMode) {

    case MODE_NORMAL:

      // If transitioning out of sleep, complete the sleep event and send a telemetry tick.
      if (previousMode == MODE_SLEEP || masterSleeping || sleepStartPending || activeSleepEventId[0]) {
        triggerSleepWake();
        wakeTelemetryPending = true;
      }

      lastScheduledTelemetryAt = millis();

      // Send a fresh telemetry snapshot after waking up (never on sleep entry).
      if (wakeTelemetryPending) {
        wakeTelemetryPending = false;
        Serial.println(F("@ESP:TELEMETRY_TICK"));
      }
      break;

    case MODE_MAINTENANCE:

      if (previousMode == MODE_SLEEP || masterSleeping || sleepStartPending || activeSleepEventId[0]) {
        triggerSleepWake();
      }
      wakeTelemetryPending = false;
      break;

    case MODE_SLEEP:

      wakeTelemetryPending = false;
      triggerSleepStart();
      break;

    default:
      break;
  }

  // Publish immediately whenever the Master's state changes.
  publishMQTTStatus();

  // Update the remote-control response as well.
  publishRemoteStatus();
}
