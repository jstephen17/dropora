#pragma once
#include <Arduino.h>

class HardwareUartReceiver {
public:
    void begin(unsigned long baud);
    void end();
    bool read(char &value);
    bool takeOverflow();
    void clear();

    // Called only by the USART_RX_vect ISR.
    static void handleRxInterrupt();

private:
    static volatile char _buffer[80];
    static volatile uint8_t _head;
    static volatile uint8_t _tail;
    static volatile bool _overflow;
};
