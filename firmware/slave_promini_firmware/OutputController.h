#pragma once
#include <Arduino.h>

class OutputController {
public:
    OutputController(uint8_t solenoidPin, uint8_t relay2Pin, uint8_t relay3Pin);

    void begin();
    void setUnlocked(bool unlocked);
    void setRelay2(bool high);
    void setRelay3(bool high);
    void toggleRelay2();
    void toggleRelay3();

    bool isUnlocked() const;
    bool relay2IsHigh() const;
    bool relay3IsHigh() const;

private:
    uint8_t _solenoidPin, _relay2Pin, _relay3Pin;
    bool _unlocked, _relay2High, _relay3High;
};
