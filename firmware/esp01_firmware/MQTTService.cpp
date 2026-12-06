#include "MQTTService.h"

#include "AppState.h"
#include "NetworkConfig.h"
#include "SerialProtocol.h"
#include "DeliveryService.h"
#include "PairingService.h"
#include "TelemetryService.h"
#include "SleepService.h"
#include "MQTTService.h"


#include <ArduinoJson.h>

#include <PubSubClient.h>

void setupMQTT() {

  mqttClient.setServer(MQTT_HOST, MQTT_PORT);
  mqttClient.setCallback(mqttCallback);
  mqttClient.setBufferSize(512);

  mqttClient.setSocketTimeout(4);
  mqttClient.setKeepAlive(30);
}

void connectMQTT() {

  if (WiFi.status() != WL_CONNECTED) {
    return;
  }

  if (mqttClient.connected()) {
    return;
  }

  char clientID[40];

  snprintf(
    clientID,
    sizeof(clientID),
    "DROPORA_%06X",
    ESP.getChipId()
  );

  bool connected = mqttClient.connect(
    clientID,
    MQTT_USERNAME,
    MQTT_PASSWORD
  );

  if (!connected) {
    return;
  }

  mqttClient.subscribe(TOPIC_MAINTENANCE_REQ);
  mqttClient.subscribe(TOPIC_REMOTE_REQ);
  mqttClient.subscribe(TOPIC_STATUS_REQ);

  // Publish current state if the Master has already confirmed it.
  if (masterModeKnown) {
    publishMQTTStatus();
  }
}

void updateMQTT() {

  if (WiFi.status() != WL_CONNECTED) {
    return;
  }

  if (!mqttClient.connected()) {

    if (millis() - lastMQTTReconnect >= MQTT_RECONNECT_INTERVAL_MS) {
      lastMQTTReconnect = millis();
      connectMQTT();
    }

    return;
  }

  mqttClient.loop();

  // Periodic status publication.
  if (millis() - lastMQTTStatus >= MQTT_STATUS_INTERVAL_MS) {

    lastMQTTStatus = millis();

    if (masterModeKnown) {
      publishMQTTStatus();
    }
  }
}

void mqttCallback(
  char* topic,
  byte* payload,
  unsigned int length
) {

  String message;
  message.reserve(length + 1);

  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }

  if (strcmp(topic, TOPIC_MAINTENANCE_REQ) == 0) {

    handleMaintenanceRequest(message);

  } else if (strcmp(topic, TOPIC_REMOTE_REQ) == 0) {

    handleRemoteRequest(message);

  } else if (strcmp(topic, TOPIC_STATUS_REQ) == 0) {

    handleStatusRequest();
  }
}

void handleMaintenanceRequest(const String &payload) {

  StaticJsonDocument<128> doc;

  DeserializationError error = deserializeJson(doc, payload);

  if (error) {
    return;
  }

  const char* action = doc["action"] | "";

  if (strcmp(action, "start") == 0) {

    maintenanceStreaming = true;
    lastMaintenancePublish = 0;

    // Tell the Master to enter maintenance mode.
    setMasterMode("MAINTENANCE");

    // Request its latest raw sensor data.
    Serial.println(F("@ESP:TELEMETRY_TICK"));

  } else if (strcmp(action, "stop") == 0) {

    maintenanceStreaming = false;

    // Return to normal operating mode.
    setMasterMode("NORMAL");
  }
}

void handleRemoteRequest(const String &payload) {

  StaticJsonDocument<192> doc;

  DeserializationError error = deserializeJson(doc, payload);

  if (error) {
    return;
  }

  const char* lock = doc["lock"] | "";
  const char* sleep = doc["sleep"] | "";

  // SOLENOID CONTROL
  if (strcmp(lock, "locked") == 0) {

    Serial.println(F("@ESP:LOCK"));
    remoteLockState = true;

  } else if (strcmp(lock, "unlocked") == 0) {

    Serial.println(F("@ESP:UNLOCK"));
    remoteLockState = false;
  }

  // MASTER SLEEP / WAKE CONTROL
  if (strcmp(sleep, "on") == 0) {

    maintenanceStreaming = false;

    setMasterMode("SLEEP");

  } else if (strcmp(sleep, "off") == 0) {

    // Wake-up pulse on ESP GPIO2.
    pinMode(2, OUTPUT);
    delay(50);
    digitalWrite(2, LOW);
    delay(20);
    digitalWrite(2, HIGH);
    delay(100);
    setMasterMode("NORMAL");
  }

  publishRemoteStatus();
}

void handleStatusRequest() {

  // Ask the Master for its actual operating mode.
  Serial.println(F("@ESP:STATUS?"));

  // If the state is already known, publish the latest confirmed state.
  if (masterModeKnown) {
    publishMQTTStatus();
  }
}

const char* getMasterModeString() {

  if (!masterModeKnown) {
    return "UNKNOWN";
  }

  switch (masterMode) {

    case MODE_NORMAL:
      return "NORMAL";

    case MODE_SLEEP:
      return "SLEEP";

    case MODE_MAINTENANCE:
      return "MAINTENANCE";

    default:
      return "UNKNOWN";
  }
}

void publishMQTTStatus() {

  if (!mqttClient.connected() || !masterModeKnown) {
    return;
  }

  StaticJsonDocument<128> doc;

  doc["status"] = getMasterModeString();

  char output[128];
  serializeJson(doc, output, sizeof(output));

  mqttClient.publish(
    TOPIC_STATUS_RES,
    output,
    true
  );

  lastMQTTStatus = millis();
}

void publishRemoteStatus() {

  if (!mqttClient.connected()) {
    return;
  }

  StaticJsonDocument<128> doc;

  doc["lock"] = remoteLockState ? "locked" : "unlocked";

  doc["sleep"] =
    (masterModeKnown && masterMode == MODE_SLEEP) ? "on" : "off";

  String output;
  serializeJson(doc, output);

  mqttClient.publish(
    TOPIC_REMOTE_RES,
    output.c_str(),
    true
  );
}

void publishMaintenanceStream() {

  if (!maintenanceStreaming) return;

  if (!mqttClient.connected()) return;

  if (!masterModeKnown || masterMode != MODE_MAINTENANCE) return;

  const unsigned long now = millis();

  if (now - lastMaintenancePublish <
      MAINTENANCE_STREAM_INTERVAL_MS) {
    return;
  }

  // Schedule the next maintenance cycle.
  lastMaintenancePublish = now;

  // Request fresh raw sensor readings from the Master.
  Serial.println(F("@ESP:TELEMETRY_TICK"));

  // Publish the latest available raw sensor JSON.
  if (!latestRawSensorJSON.length()) return;

  mqttClient.publish(
    TOPIC_MAINTENANCE_RES,
    latestRawSensorJSON.c_str()
  );
}
