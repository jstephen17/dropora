#pragma once

#include <Arduino.h>
#include "AppState.h"

void loadConfig();

void saveCredentials(const String &ssid, const String &password);

void saveRegistered(bool value);

bool connectWiFi();

void startPortal();

void handleRoot();

void handleSave();

void handleNotFound();
