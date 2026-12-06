#include "DoorSensor.h"

DoorSensor::DoorSensor(uint8_t pin, uint8_t closedLevel,
                       unsigned long debounceMs)
    : _pin(pin),
      _closedLevel(closedLevel),
      _debounceMs(debounceMs),
      _stableClosed(false),
      _lastRawClosed(false),
      _stateChangedAt(0) {}

void DoorSensor::begin() {
    pinMode(_pin, INPUT_PULLUP);

    _stableClosed = (digitalRead(_pin) == _closedLevel);
    _lastRawClosed = _stableClosed;
    _stateChangedAt = millis();
}

DoorTransition DoorSensor::update() {
    const bool rawClosed = (digitalRead(_pin) == _closedLevel);

    if (rawClosed != _lastRawClosed) {
        _lastRawClosed = rawClosed;
        _stateChangedAt = millis();
    }

    if (millis() - _stateChangedAt < _debounceMs) {
        return DOOR_NO_CHANGE;
    }

    if (rawClosed == _stableClosed) {
        return DOOR_NO_CHANGE;
    }

    _stableClosed = rawClosed;
    return _stableClosed ? DOOR_CLOSED : DOOR_OPENED;
}

bool DoorSensor::isClosed() const {
    return _stableClosed;
}

int DoorSensor::readRaw() const {
    return digitalRead(_pin);
}
