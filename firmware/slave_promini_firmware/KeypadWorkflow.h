#pragma once
#include <Arduino.h>
#include <Keypad.h>
#include "LockerDisplay.h"
#include "MasterLink.h"


class KeypadWorkflow {
public:
    KeypadWorkflow(LockerDisplay &display, MasterLink &link);

    void begin();
    void update();

    void setPairingStatus(bool paired);
    void onPairReceived();
    void onPairInvalid();
    void onPairError();
    void onParcelReceived();
    void onRejected();
    void onDoorNotClosed();
    void onBusy();
    void onEspTimeout();
    void onEspError();
    void onAccessGranted();

private:
    LockerDisplay &_display;
    MasterLink &_link;
    Keypad _keypad;

    char _selectedCourier;
    char _tracking[21];
    byte _trackingLength;

    char _pairCode[5];
    byte _pairCodeLength;
    bool _pairCodeEntryActive;
    bool _pairingStatusKnown;
    bool _devicePaired;
    bool _waitingForPairResult;
    unsigned long _pairSubmittedAt;

    bool _waitingForResult;
    unsigned long _parcelSubmittedAt;

    bool _resultDisplayActive;
    unsigned long _resultDisplayStartedAt;

    void resetEntry();
    void showResult(const char *line1, const char *line2);
    void submitPairCode();
    void submitParcel();
};
