#include "UltrasonicSensor.h"

UltrasonicSensor::UltrasonicSensor(uint8_t triggerPin, uint8_t echoPin,
                                   unsigned long timeoutUs)
    : _triggerPin(triggerPin),
      _echoPin(echoPin),
      _timeoutUs(timeoutUs) {}

void UltrasonicSensor::begin() {
    pinMode(_triggerPin, OUTPUT);
    pinMode(_echoPin, INPUT);
    digitalWrite(_triggerPin, LOW);
}

unsigned long UltrasonicSensor::readEchoDuration() {
    digitalWrite(_triggerPin, LOW);
    delayMicroseconds(2);

    digitalWrite(_triggerPin, HIGH);
    delayMicroseconds(10);

    digitalWrite(_triggerPin, LOW);

    return pulseIn(_echoPin, HIGH, _timeoutUs);
}
