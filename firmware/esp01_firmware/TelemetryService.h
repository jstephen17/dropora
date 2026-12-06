#pragma once

#include <Arduino.h>
#include "AppState.h"

void updateTelemetryRequestPolling();

void updateScheduledTelemetry();

void dispatchPendingTelemetryRequest();

bool isValidTelemetryRequestId(const char *requestId);

bool fetchPendingTelemetryRequest();

bool processRawSensorData(const String &payload);

bool postTelemetry(const String &payload);

bool postDoorEvent(const String &payload);

bool postJSON(const char *path, const String &body, int &statusCode);
