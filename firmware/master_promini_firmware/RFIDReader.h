#pragma once

#include <Arduino.h>
#include <MFRC522.h>

class RFIDReader {
public:
    RFIDReader(uint8_t ssPin, uint8_t resetPin);

    void begin();
    bool pollAuthorizedCard();

private:
    MFRC522 _reader;

    bool isAuthorized() const;
};
