#include "LockerDisplay.h"

LockerDisplay::LockerDisplay(uint8_t address, uint8_t columns, uint8_t rows)
    : _lcd(address, columns, rows) {}

void LockerDisplay::begin() {
    _lcd.init();
    _lcd.backlight();
}
void LockerDisplay::clear() { _lcd.clear(); }

void LockerDisplay::showCheckingPair() {
    clear(); _lcd.setCursor(0,0); _lcd.print("CHECKING PAIR");
    _lcd.setCursor(0,1); _lcd.print("PLEASE WAIT");
}
void LockerDisplay::showCourierHome() {
    clear(); _lcd.setCursor(0,0); _lcd.print("A:J&T  B:SPX");
    _lcd.setCursor(0,1); _lcd.print("C:FLASH  D:send");
}
void LockerDisplay::showPairingPrompt() {
    clear(); _lcd.setCursor(0,0); _lcd.print("NOT PAIRED");
    _lcd.setCursor(0,1); _lcd.print("# TO PAIR");
}
void LockerDisplay::showPairCodeEntry(byte length) {
    clear(); _lcd.setCursor(0,0); _lcd.print("ENTER 4-DIGIT");
    _lcd.setCursor(0,1);
    for (byte i=0; i<length; ++i) _lcd.print('*');
}
void LockerDisplay::showTrackingEntry(char courier, const char *tracking) {
    const char *name = courier == 'A' ? "J&T" : courier == 'B' ? "SPX" : courier == 'C' ? "FLASH" : "";
    clear(); _lcd.setCursor(0,0); _lcd.print(name); _lcd.print(" ID *=del D");
    _lcd.setCursor(0,1); _lcd.print(tracking);
}
void LockerDisplay::showWaitingForValidation() {
    clear(); _lcd.setCursor(0,0); _lcd.print("PARCEL RECEIVED");
    _lcd.setCursor(0,1); _lcd.print("Validating...");
}
void LockerDisplay::showPairingWait() {
    clear(); _lcd.setCursor(0,0); _lcd.print("PAIRING DEVICE");
    _lcd.setCursor(0,1); _lcd.print("PLEASE WAIT");
}
void LockerDisplay::showParcelWait() {
    clear(); _lcd.setCursor(0,0); _lcd.print("Checking parcel");
    _lcd.setCursor(0,1); _lcd.print("Waiting for ESP");
}
void LockerDisplay::showResult(const char *line1, const char *line2) {
    clear(); _lcd.setCursor(0,0); _lcd.print(line1);
    _lcd.setCursor(0,1); _lcd.print(line2);
}
