#include "SerialProtocol.h"

#include "AppState.h"
#include "NetworkConfig.h"
#include "SerialProtocol.h"
#include "DeliveryService.h"
#include "PairingService.h"
#include "TelemetryService.h"
#include "SleepService.h"
#include "MQTTService.h"


#include <ArduinoJson.h>

void processSerial() {
  while (Serial.available()) {
    char c = (char)Serial.read();

    if (c == '\r') continue;

    if (c == '\n') {
      if (serialLine.length()) {
        String payload = serialLine;
        serialLine = "";
        processSerialMessage(payload);
      }
      continue;
    }

    if (serialLine.length() < SERIAL_LINE_MAX) {
      serialLine += c;
    } else {
      serialLine = "";
      sendSerialStatus("ERR_LINE_TOO_LONG");
    }
  }
}

void processSerialMessage(const String &payload) {

  // MASTER OPERATING MODE NOTIFICATION
  if (payload.startsWith("@MASTER:MODE:")) {

    const char *mode = payload.c_str() + 13;

    if (strcmp(mode, "NORMAL") == 0) {
      updateMasterMode(MODE_NORMAL);
    }
    else if (strcmp(mode, "MAINTENANCE") == 0) {
      updateMasterMode(MODE_MAINTENANCE);
    }
    else if (strcmp(mode, "SLEEP") == 0) {
      updateMasterMode(MODE_SLEEP);
    }

    return;
  }

  // MASTER OPERATING STATUS RESPONSE
  if (payload.startsWith("@MASTER:STATUS:")) {

    const char *mode = payload.c_str() + 15;

    if (strcmp(mode, "NORMAL") == 0) {
      updateMasterMode(MODE_NORMAL);
    }
    else if (strcmp(mode, "MAINTENANCE") == 0) {
      updateMasterMode(MODE_MAINTENANCE);
    }
    else if (strcmp(mode, "SLEEP") == 0) {
      updateMasterMode(MODE_SLEEP);
    }

    return;
  }

  if (payload == "@MASTER:SLEEP") {

    updateMasterMode(MODE_SLEEP);
    sendSerialStatus("MASTER_SLEEPING");
    return;
  }

  // MASTER WOKE UP
  if (payload == "@MASTER:AWAKE") {

    triggerSleepWake();

    wakeTelemetryPending = true;

    masterModeKnown = false;
    masterMode = MODE_SLEEP;

    // Ask for its actual current operating mode.
    Serial.println(F("@ESP:STATUS?"));
    lastStatusQuery = millis();

    sendSerialStatus("MASTER_AWAKE");

    dispatchPendingTelemetryRequest();

    return;
  }

  if (payload == "@MASTER:SLAVE_SLEEP") {
    sendSerialStatus("SLAVE_SLEEPING");
    return;
  }

  if (payload == "@MASTER:SLAVE_AWAKE") {
    sendSerialStatus("SLAVE_AWAKE");
    return;
  }

  if (payload.startsWith("@ACT:")) {
    return;
  }

  if (payload.startsWith("@PARCEL:")) {
    processParcelSubmission(payload.c_str());
    return;
  }

  if (payload.startsWith("@PAIR:")) {
    processPairCode(payload.c_str());
    return;
  }

  // MASTER JSON PROTOCOL
  StaticJsonDocument<384> incoming;
  DeserializationError error = deserializeJson(incoming, payload);

  if (error || !incoming.is<JsonObject>()) {
    return;
  }

  const char *type = incoming["type"] | "";

  if (strcmp(type, "door_event") == 0) {
    postDoorEvent(payload);

  } else if (strcmp(type, "raw_sensor_data") == 0) {

    latestRawSensorJSON = payload;

    if (masterModeKnown && masterMode == MODE_MAINTENANCE) {
      return;
    }

    // Do not upload normal telemetry while sleeping.
    if (masterModeKnown && masterMode == MODE_SLEEP) {
      return;
    }

    processRawSensorData(payload);

  } else if (strcmp(type, "telemetry") == 0) {
    postTelemetry(payload);

  } else {
    sendSerialStatus("ERR_UNKNOWN_MESSAGE_TYPE");
  }
}

void sendSerialStatus(const char *status) {
  Serial.print(F("{\"status\":\""));
  Serial.print(status);
  Serial.println(F("\"}"));
}

void setMasterMode(const char *mode) {

  Serial.print(F("@ESP:SET_MODE:"));
  Serial.println(mode);
}
