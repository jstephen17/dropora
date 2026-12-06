#pragma once

#include <Arduino.h>
#include <HX711.h>

// Encapsulates the HX711 load-cell amplifier.
class LoadCellSensor {
public:
    LoadCellSensor(uint8_t doutPin, uint8_t sckPin);

    void begin(bool tareOnStart = true);
    bool isReady();
    long readRaw();
    long getOffset();

private:
    HX711 _scale;
    uint8_t _doutPin;
    uint8_t _sckPin;
};
