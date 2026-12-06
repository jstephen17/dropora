#pragma once

#include <Arduino.h>
#include "AppState.h"

void setupMQTT();

void connectMQTT();

void updateMQTT();

void mqttCallback(
  char* topic,
  byte* payload,
  unsigned int length
);

void handleMaintenanceRequest(const String &payload);

void handleRemoteRequest(const String &payload);

void handleStatusRequest();

const char* getMasterModeString();

void publishMQTTStatus();

void publishRemoteStatus();

void publishMaintenanceStream();
