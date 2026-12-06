#pragma once

#include <Arduino.h>

enum DoorTransition {
    DOOR_NO_CHANGE,
    DOOR_OPENED,
    DOOR_CLOSED
};

class DoorSensor {
public:
    DoorSensor(uint8_t pin, uint8_t closedLevel = HIGH,
               unsigned long debounceMs = 40UL);

    void begin();
    DoorTransition update();

    bool isClosed() const;
    int readRaw() const;

private:
    uint8_t _pin;
    uint8_t _closedLevel;
    unsigned long _debounceMs;

    bool _stableClosed;
    bool _lastRawClosed;
    unsigned long _stateChangedAt;
};
