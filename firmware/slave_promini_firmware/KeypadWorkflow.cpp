#include "KeypadWorkflow.h"
#include <stdio.h>
#include <string.h>
#include "SlaveConfig.h"

static char KEY_MAP[KEYPAD_ROWS][KEYPAD_COLS] = {
    {'1','2','3','A'}, {'4','5','6','B'},
    {'7','8','9','C'}, {'*','0','#','D'}
};

KeypadWorkflow::KeypadWorkflow(LockerDisplay &display, MasterLink &link)
    : _display(display), _link(link),
      _keypad(makeKeymap(KEY_MAP),
              KEYPAD_ROW_PINS,
              KEYPAD_COL_PINS,
              KEYPAD_ROWS, KEYPAD_COLS),
      _selectedCourier('\0'), _trackingLength(0), _pairCodeLength(0),
      _pairCodeEntryActive(false), _pairingStatusKnown(false), _devicePaired(false),
      _waitingForPairResult(false), _pairSubmittedAt(0),
      _waitingForResult(false), _parcelSubmittedAt(0),
      _resultDisplayActive(false), _resultDisplayStartedAt(0) {
    _tracking[0] = '\0';
    _pairCode[0] = '\0';
}

void KeypadWorkflow::begin() { resetEntry(); }

void KeypadWorkflow::resetEntry() {
    _selectedCourier = '\0';
    _trackingLength = 0; _tracking[0] = '\0';
    _pairCodeLength = 0; _pairCode[0] = '\0';
    _pairCodeEntryActive = false;
    _waitingForResult = false;
    _waitingForPairResult = false;
    _resultDisplayActive = false;

    if (!_pairingStatusKnown) _display.showCheckingPair();
    else if (!_devicePaired) _display.showPairingPrompt();
    else _display.showCourierHome();
}

void KeypadWorkflow::showResult(const char *line1, const char *line2) {
    _waitingForResult = false;
    _waitingForPairResult = false;
    _display.showResult(line1, line2);
    _resultDisplayActive = true;
    _resultDisplayStartedAt = millis();
}

void KeypadWorkflow::setPairingStatus(bool paired) {
    _pairingStatusKnown = true;
    _devicePaired = paired;
    resetEntry();
}

void KeypadWorkflow::submitPairCode() {
    if (_pairCodeLength != PAIR_CODE_LENGTH) return;
    char message[16];
    const int count = snprintf(message, sizeof(message), "@PAIR:%s", _pairCode);
    if (count <= 0 || count >= (int)sizeof(message)) {
        showResult("PAIR CODE ERROR", "Try again"); return;
    }
    _link.sendLine(message);
    _pairCodeEntryActive = false;
    _waitingForPairResult = true;
    _pairSubmittedAt = millis();
    _display.showPairingWait();
}

void KeypadWorkflow::submitParcel() {
    if (_selectedCourier == '\0' || _trackingLength < TRACKING_ID_MIN_LENGTH) {
        showResult("ID TOO SHORT", "Enter 5+ digits"); return;
    }
    char message[48];
    const int count = snprintf(message, sizeof(message), "@PARCEL:%c:%s",
                               _selectedCourier, _tracking);
    if (count <= 0 || count >= (int)sizeof(message)) {
        showResult("ENTRY TOO LONG", "Try again"); return;
    }
    _link.sendLine(message);
    _waitingForResult = true;
    _parcelSubmittedAt = millis();
    _display.showParcelWait();
}

void KeypadWorkflow::update() {
    const unsigned long now = millis();

    if (_resultDisplayActive) {
        if (now - _resultDisplayStartedAt >= RESULT_DISPLAY_MS) resetEntry();
        return;
    }
    if (_waitingForResult) {
        if (now - _parcelSubmittedAt >= ESP_RESPONSE_TIMEOUT)
            showResult("NO ESP RESPONSE", "Check connection");
        return;
    }
    if (_waitingForPairResult) {
        if (now - _pairSubmittedAt >= ESP_RESPONSE_TIMEOUT)
            showResult("PAIR TIMEOUT", "Try again");
        return;
    }
    if (!_pairingStatusKnown) return;

    const char key = _keypad.getKey();
    if (!key) return;

    if (!_devicePaired) {
        if (!_pairCodeEntryActive) {
            if (key == '#') {
                _pairCodeLength = 0; _pairCode[0] = '\0';
                _pairCodeEntryActive = true;
                _display.showPairCodeEntry(_pairCodeLength);
            }
            return;
        }
        if (key == '*') {
            if (_pairCodeLength > 0) {
                --_pairCodeLength; _pairCode[_pairCodeLength] = '\0';
                _display.showPairCodeEntry(_pairCodeLength);
            }
            return;
        }
        if (key == 'D') {
            _pairCodeEntryActive = false;
            _pairCodeLength = 0; _pairCode[0] = '\0';
            _display.showPairingPrompt();
            return;
        }
        if (key >= '0' && key <= '9' && _pairCodeLength < PAIR_CODE_LENGTH) {
            _pairCode[_pairCodeLength++] = key;
            _pairCode[_pairCodeLength] = '\0';
            _display.showPairCodeEntry(_pairCodeLength);
            if (_pairCodeLength == PAIR_CODE_LENGTH) submitPairCode();
        }
        return;
    }

    if (key == 'A' || key == 'B' || key == 'C') {
        _selectedCourier = key;
        _trackingLength = 0; _tracking[0] = '\0';
        _display.showTrackingEntry(_selectedCourier, _tracking);
        return;
    }
    if (key == '*') {
        if (_trackingLength > 0) {
            --_trackingLength; _tracking[_trackingLength] = '\0';
            _display.showTrackingEntry(_selectedCourier, _tracking);
        }
        return;
    }
    if (key == 'D') { submitParcel(); return; }
    if (key >= '0' && key <= '9' && _selectedCourier != '\0') {
        if (_trackingLength < TRACKING_ID_MAX_LENGTH) {
            _tracking[_trackingLength++] = key;
            _tracking[_trackingLength] = '\0';
            _display.showTrackingEntry(_selectedCourier, _tracking);
        }
    }
}

void KeypadWorkflow::onPairReceived() {
    _waitingForPairResult = true;
    _pairSubmittedAt = millis();
    _display.showPairingWait();
}
void KeypadWorkflow::onPairInvalid() { showResult("INVALID PAIR CODE", "Try again"); }
void KeypadWorkflow::onPairError() { showResult("PAIRING ERROR", "Try again"); }
void KeypadWorkflow::onParcelReceived() {
    if (_waitingForResult) _display.showWaitingForValidation();
}
void KeypadWorkflow::onRejected() { showResult("INVALID TRACKING", "Access denied"); }
void KeypadWorkflow::onDoorNotClosed() { showResult("DOOR NOT CLOSED", "Close door first"); }
void KeypadWorkflow::onBusy() { showResult("SYSTEM BUSY", "Try again"); }
void KeypadWorkflow::onEspTimeout() { showResult("ESP NO RESPONSE", "Try again"); }
void KeypadWorkflow::onEspError() { showResult("ESP ERROR", "Try again"); }
void KeypadWorkflow::onAccessGranted() { showResult("ACCESS GRANTED", "Solenoid unlocked"); }
