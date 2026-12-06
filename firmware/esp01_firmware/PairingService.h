#pragma once

#include <Arduino.h>
#include "AppState.h"

void processPairCode(const char *line);

void updatePairingStatusPolling();

bool checkPairingStatus();

bool registerDevice();
