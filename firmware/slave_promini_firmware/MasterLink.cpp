#include "MasterLink.h"
#include "SlaveConfig.h"

MasterLink::MasterLink(uint8_t softwareRxPin, uint8_t softwareTxPin)
    : _txSerial(softwareRxPin, softwareTxPin) {}

void MasterLink::begin(unsigned long baud) {
    _txSerial.begin(baud);
    _rx.begin(baud);
}

void MasterLink::sendLine(const char *message) {
    _txSerial.println(message);
}

bool MasterLink::readCommandByte(char &value) {
    return _rx.read(value);
}

bool MasterLink::takeReceiveOverflow() {
    return _rx.takeOverflow();
}

void MasterLink::flushTransmit() {
    _txSerial.flush();
}

void MasterLink::stop() {
    _txSerial.end();
    _rx.end();
}

void MasterLink::restore(unsigned long baud) {
    pinMode(SOFTWARE_RX_PIN, INPUT_PULLUP);
    pinMode(SOFTWARE_TX_PIN, OUTPUT);
    digitalWrite(SOFTWARE_TX_PIN, HIGH);
    _txSerial.begin(baud);
    _txSerial.listen();

    while (_txSerial.available()) _txSerial.read();

    _rx.begin(baud);
    _rx.clear();
}

void MasterLink::clearReceiveState() {
    _rx.clear();
}
