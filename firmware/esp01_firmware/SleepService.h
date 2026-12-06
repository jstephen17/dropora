#pragma once

#include <Arduino.h>
#include "AppState.h"

bool isValidSleepEventId(const char *eventId);

void triggerSleepStart();

void triggerSleepWake();

bool startSleepEvent();

bool completeSleepEvent();

void updateSleepEventLogging();

void updateMasterMode(OperatingMode newMode);
