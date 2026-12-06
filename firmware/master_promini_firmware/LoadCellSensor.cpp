#include "LoadCellSensor.h"
#include <Arduino.h>

LoadCellSensor::LoadCellSensor(uint8_t doutPin, uint8_t sckPin)
    : _doutPin(doutPin), _sckPin(sckPin) {}

void LoadCellSensor::begin(bool tareOnStart) {
    _scale.begin(_doutPin, _sckPin);

    delay(1000);

    if (tareOnStart && _scale.is_ready()) {
        //_scale.tare();
        _scale.set_offset(71797);
    }
}

bool LoadCellSensor::isReady() {
    return _scale.is_ready();
}

long LoadCellSensor::readRaw() {
    return _scale.is_ready() ? _scale.read() : 0;
}

long LoadCellSensor::getOffset() {
    return _scale.get_offset();
}
