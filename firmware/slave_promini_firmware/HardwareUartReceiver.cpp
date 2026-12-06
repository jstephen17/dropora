#include "HardwareUartReceiver.h"
#include <avr/interrupt.h>

volatile char HardwareUartReceiver::_buffer[80];
volatile uint8_t HardwareUartReceiver::_head = 0;
volatile uint8_t HardwareUartReceiver::_tail = 0;
volatile bool HardwareUartReceiver::_overflow = false;

void HardwareUartReceiver::begin(unsigned long baud) {
    const uint16_t setting = (F_CPU / (16UL * baud)) - 1;
    const uint8_t oldSREG = SREG;
    cli();

    UCSR0B = 0;
    UCSR0A = 0;
    UBRR0H = (uint8_t)(setting >> 8);
    UBRR0L = (uint8_t)setting;
    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);
    UCSR0B = (1 << RXEN0) | (1 << RXCIE0); // RX + RX interrupt; TX disabled

    SREG = oldSREG;
}

void HardwareUartReceiver::end() {
    const uint8_t oldSREG = SREG;
    cli();
    UCSR0B = 0;
    SREG = oldSREG;
}

bool HardwareUartReceiver::read(char &value) {
    bool available = false;
    noInterrupts();
    if (_tail != _head) {
        value = _buffer[_tail];
        _tail = (_tail + 1) % 80;
        available = true;
    }
    interrupts();
    return available;
}

bool HardwareUartReceiver::takeOverflow() {
    noInterrupts();
    const bool result = _overflow;
    _overflow = false;
    interrupts();
    return result;
}

void HardwareUartReceiver::clear() {
    noInterrupts();
    _head = 0;
    _tail = 0;
    _overflow = false;
    interrupts();
}

void HardwareUartReceiver::handleRxInterrupt() {
    const char received = UDR0;
    const uint8_t next = (_head + 1) % 80;

    if (next != _tail) {
        _buffer[_head] = received;
        _head = next;
    } else {
        _overflow = true;
    }
}

ISR(USART_RX_vect) {
    HardwareUartReceiver::handleRxInterrupt();
}
