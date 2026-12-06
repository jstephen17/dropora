#include "OutputController.h"

OutputController::OutputController(uint8_t solenoidPin, uint8_t relay2Pin, uint8_t relay3Pin)
    : _solenoidPin(solenoidPin), _relay2Pin(relay2Pin), _relay3Pin(relay3Pin),
      _unlocked(false), _relay2High(true), _relay3High(true) {}

void OutputController::begin() {
    digitalWrite(_solenoidPin, LOW);
    digitalWrite(_relay2Pin, HIGH);
    digitalWrite(_relay3Pin, HIGH);
    pinMode(_solenoidPin, OUTPUT);
    pinMode(_relay2Pin, OUTPUT);
    pinMode(_relay3Pin, OUTPUT);
    _unlocked = false;
    _relay2High = true;
    _relay3High = true;
}

void OutputController::setUnlocked(bool unlocked) {
    _unlocked = unlocked;
    digitalWrite(_solenoidPin, unlocked ? HIGH : LOW);
}
void OutputController::setRelay2(bool high) {
    _relay2High = high;
    digitalWrite(_relay2Pin, high ? HIGH : LOW);
}
void OutputController::setRelay3(bool high) {
    _relay3High = high;
    digitalWrite(_relay3Pin, high ? HIGH : LOW);
}
void OutputController::toggleRelay2() { setRelay2(!_relay2High); }
void OutputController::toggleRelay3() { setRelay3(!_relay3High); }
bool OutputController::isUnlocked() const { return _unlocked; }
bool OutputController::relay2IsHigh() const { return _relay2High; }
bool OutputController::relay3IsHigh() const { return _relay3High; }
