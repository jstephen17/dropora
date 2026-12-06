#include "RFIDReader.h"

#include <SPI.h>
#include <avr/pgmspace.h>


static const byte ALLOWED_UIDS[][4] PROGMEM = {
    {0x0B, 0xD7, 0x6A, 0xE7},
    {0xAB, 0xB6, 0x8C, 0xCA},
    {0xC3, 0x4C, 0x11, 0x31}
};

static const byte RFID_COUNT =
    sizeof(ALLOWED_UIDS) / sizeof(ALLOWED_UIDS[0]);

RFIDReader::RFIDReader(uint8_t ssPin, uint8_t resetPin)
    : _reader(ssPin, resetPin) {}

void RFIDReader::begin() {
    SPI.begin();
    _reader.PCD_Init();
}

bool RFIDReader::isAuthorized() const {
    if (_reader.uid.size != 4) {
        return false;
    }

    for (byte card = 0; card < RFID_COUNT; ++card) {
        bool match = true;

        for (byte i = 0; i < 4; ++i) {
            const byte allowedByte = pgm_read_byte(&ALLOWED_UIDS[card][i]);

            if (_reader.uid.uidByte[i] != allowedByte) {
                match = false;
                break;
            }
        }

        if (match) {
            return true;
        }
    }

    return false;
}

bool RFIDReader::pollAuthorizedCard() {
    if (!_reader.PICC_IsNewCardPresent()) {
        return false;
    }

    if (!_reader.PICC_ReadCardSerial()) {
        return false;
    }

    const bool authorized = isAuthorized();

    _reader.PICC_HaltA();
    _reader.PCD_StopCrypto1();

    return authorized;
}
