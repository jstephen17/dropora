#pragma once

#include <Arduino.h>
#include "AppState.h"

void processParcelSubmission(const char *line);

bool courierCodeMatchesType(char courierCode, const char *courierType);

bool parcelDigitsMatch(const char *parcelId, const char *enteredDigits);

int findMatchingDelivery(char courierCode, const char *enteredDigits);

void removeCachedDelivery(uint8_t index);

void updateDeliveryPolling();

bool fetchPendingDeliveries();

bool patchDeliveryReceived(const char *deliveryId);
