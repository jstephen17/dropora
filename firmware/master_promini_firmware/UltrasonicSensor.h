#pragma once

#include <Arduino.h>

class UltrasonicSensor {
public:
    UltrasonicSensor(uint8_t triggerPin, uint8_t echoPin,
                     unsigned long timeoutUs = 25000UL);

    void begin();
    unsigned long readEchoDuration();

private:
    uint8_t _triggerPin;
    uint8_t _echoPin;
    unsigned long _timeoutUs;
};
