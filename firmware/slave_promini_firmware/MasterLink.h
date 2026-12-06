#pragma once
#include <Arduino.h>
#include <SoftwareSerial.h>
#include "HardwareUartReceiver.h"

// SoftwareSerial TX sends messages to the Master; the hardware UART RX
// receives commands from the Master. Hardware UART TX is intentionally off.
class MasterLink {
public:
    MasterLink(uint8_t softwareRxPin, uint8_t softwareTxPin);

    void begin(unsigned long baud);
    void sendLine(const char *message);
    bool readCommandByte(char &value);
    bool takeReceiveOverflow();

    void flushTransmit();
    void stop();
    void restore(unsigned long baud);
    void clearReceiveState();

private:
    SoftwareSerial _txSerial;
    HardwareUartReceiver _rx;
};
