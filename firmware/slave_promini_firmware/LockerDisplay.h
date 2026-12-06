#pragma once
#include <Arduino.h>
#include <LiquidCrystal_I2C.h>

// LCD presentation only. No keypad, protocol, or parcel state is stored here.
class LockerDisplay {
public:
    LockerDisplay(uint8_t address, uint8_t columns, uint8_t rows);
    void begin();
    void showCheckingPair();
    void showCourierHome();
    void showPairingPrompt();
    void showPairCodeEntry(byte length);
    void showTrackingEntry(char courier, const char *tracking);
    void showWaitingForValidation();
    void showPairingWait();
    void showParcelWait();
    void showResult(const char *line1, const char *line2);

private:
    LiquidCrystal_I2C _lcd;
    void clear();
};
