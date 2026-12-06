#pragma once

#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <PubSubClient.h>

#include "DroporaConfig.h"

enum OperatingMode {
  MODE_NORMAL = 0,
  MODE_MAINTENANCE,
  MODE_SLEEP,
  MODE_COUNT
};

struct SavedConfig {
  char marker[4];
  char ssid[33];
  char password[64];
  uint8_t registered;
};

struct CachedDelivery {
  char id[40];
  char courierType[16];
  char parcelId[32];
};

// Shared hardware/network objects.
extern WiFiClient mqttPlainClient;
extern PubSubClient mqttClient;
extern ESP8266WebServer server;

// Shared persistent and cached data.
extern SavedConfig config;
extern CachedDelivery deliveries[MAX_CACHED_DELIVERIES];
extern uint8_t cachedDeliveryCount;
extern String lastHttpResponse;
extern String serialLine;
extern String latestRawSensorJSON;
extern char activeSleepEventId[21];
extern char pendingTelemetryRequestId[21];

// MQTT state.
extern unsigned long lastMQTTReconnect;
extern unsigned long lastMQTTStatus;
extern unsigned long lastMaintenancePublish;
extern unsigned long lastStatusQuery;
extern bool maintenanceStreaming;
extern bool remoteLockState;

// Operating mode and sleep event state.
extern OperatingMode masterMode;
extern bool masterModeKnown;
extern bool sleepStartPending;
extern bool sleepWakePending;
extern unsigned long lastSleepEventRetry;

// Wi-Fi / portal / registration state.
extern bool portalStarted;
extern bool wifiWasConnected;
extern bool hasSuccessfulDeliveryFetch;
extern bool deliveryCacheTruncated;
extern bool pairingStatusKnown;
extern bool devicePaired;
extern unsigned long lastPairingStatusPoll;
extern bool hasAttemptedPairingStatusPoll;
extern unsigned long lastRegistrationAttempt;
extern unsigned long lastWiFiAttempt;
extern unsigned long lastDeliveryFetch;
extern unsigned long lastTelemetryRequestPoll;
extern bool hasAttemptedTelemetryRequestPoll;
extern unsigned long lastDeliveryFetchAttempt;
extern bool hasAttemptedDeliveryFetch;
extern unsigned long lastScheduledTelemetryAt;

// Master / telemetry coordination.
extern bool masterSleeping;
extern bool telemetryRequestDispatched;
extern bool wakeTelemetryPending;
