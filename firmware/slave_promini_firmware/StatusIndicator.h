#pragma once
#include <Arduino.h>

class StatusIndicator {
public:
    StatusIndicator(uint8_t ledPin, unsigned long blinkInterval, unsigned long awakeInterval);
    void begin();
    void update();
    bool awakeMessageDue();
    bool ledState() const;

private:
    uint8_t _pin;
    unsigned long _blinkInterval, _awakeInterval;
    unsigned long _lastBlink, _lastAwake;
    bool _ledState;
};
