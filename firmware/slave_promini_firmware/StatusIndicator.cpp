#include "StatusIndicator.h"

StatusIndicator::StatusIndicator(uint8_t ledPin, unsigned long blinkInterval, unsigned long awakeInterval)
    : _pin(ledPin), _blinkInterval(blinkInterval), _awakeInterval(awakeInterval),
      _lastBlink(0), _lastAwake(0), _ledState(false) {}

void StatusIndicator::begin() {
    pinMode(_pin, OUTPUT);
    digitalWrite(_pin, LOW);
    _lastBlink = millis();
    _lastAwake = _lastBlink;
}
void StatusIndicator::update() {
    const unsigned long now = millis();
    if (now - _lastBlink >= _blinkInterval) {
        _lastBlink = now;
        _ledState = !_ledState;
        digitalWrite(_pin, _ledState);
    }
}
bool StatusIndicator::awakeMessageDue() {
    const unsigned long now = millis();
    if (now - _lastAwake >= _awakeInterval) {
        _lastAwake = now;
        return true;
    }
    return false;
}
bool StatusIndicator::ledState() const { return _ledState; }
