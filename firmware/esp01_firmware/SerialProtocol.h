#pragma once

#include <Arduino.h>
#include "AppState.h"

void processSerial();

void processSerialMessage(const String &payload);

void sendSerialStatus(const char *status);

void setMasterMode(const char *mode);
