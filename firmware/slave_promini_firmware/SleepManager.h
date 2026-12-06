#pragma once
#include <Arduino.h>
#include "MasterLink.h"
#include "OutputController.h"

// Handles ATmega328P power-down and the existing Master-driven wake pulse.
class SleepManager {
public:
    SleepManager(MasterLink &link, OutputController &outputs, uint8_t wakePin);
    void enterSleep();
    bool isSleeping() const;

private:
    MasterLink &_link;
    OutputController &_outputs;
    uint8_t _wakePin;
    bool _sleeping;
    static volatile bool _wakeRequested;
    static void wakeISR();
};
