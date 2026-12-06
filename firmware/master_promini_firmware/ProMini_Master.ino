#include <Arduino.h>
#include <SoftwareSerial.h>
#include <string.h>

#include <avr/sleep.h>
#include <avr/power.h>
#include <avr/interrupt.h>

#include "DroporaConfig.h"
#include "DoorSensor.h"
#include "RFIDReader.h"
#include "LoadCellSensor.h"
#include "UltrasonicSensor.h"

// UNLOCK METHODS
enum UnlockMethod {
  METHOD_NONE,
  METHOD_PASSCODE,
  METHOD_REMOTE,
  METHOD_RFID,
  METHOD_COURIER
};

UnlockMethod lastUnlockMethod = METHOD_NONE;

// OBJECTS
LoadCellSensor loadCell(LOADCELL_DOUT_PIN, LOADCELL_SCK_PIN);
RFIDReader rfidReader(RFID_SS_PIN, RFID_RST_PIN);
DoorSensor doorSensor(REED_PIN, DOOR_CLOSED_LEVEL, REED_DEBOUNCE_MS);
UltrasonicSensor ultrasonic(ULTRASONIC_TRIG_PIN, ULTRASONIC_ECHO_PIN);

SoftwareSerial slaveLink(
  SLAVE_RX_PIN,
  SLAVE_UNUSED_TX_PIN
);

// SENSOR STATES
bool solenoidLocked = true;
bool doorClosed = false;
bool powerSaving = false;

// SLAVE COMMUNICATION STATE
char slaveRxBuffer[SLAVE_BUFFER_SIZE];
byte slaveRxIndex = 0;

char espRxBuffer[ESP_BUFFER_SIZE];
byte espRxIndex = 0;

bool parcelValidationPending = false;
unsigned long parcelRequestStartedAt = 0;

bool pairingStatusKnown = false;
bool devicePaired = false;

// OPERATIONAL MODES
enum OperatingMode {
  MODE_NORMAL = 0,
  MODE_MAINTENANCE,
  MODE_SLEEP,
  MODE_COUNT
};

volatile OperatingMode operatingMode = MODE_NORMAL;

unsigned long lastMaintenanceBlink = 0;
bool maintenanceLedState = false;

volatile bool buttonInterrupt = false;

bool wokeFromSleep = false;
bool sleepCommandSent = false;

bool slaveAwake = false;
unsigned long lastHeartbeat = 0;

// TIMERS
unsigned long unlockStartedAt = 0;

bool autoLockActive = false;

// FUNCTION DECLARATIONS
void initializeSensors();
void updateSensors();

void sendRawData(const char *requestId = nullptr);
bool isValidRequestId(const char *requestId);
void sendDoorEvent(const char *eventType);
void sendActuatorCommand(const char *command);

void setSolenoidLocked(bool locked);
void updateAutoLock();

void pollSlaveLink();
void handleSlaveMessage(const char *message);
void pollESPLink();
void handleESPMessage(const char *message);
bool isWellFormedParcelMessage(const char *message);
void rejectCourierParcel();
void updateParcelTimeout();

void buttonISR();
void checkButton();
void checkSlaveHeartbeat();
void enterSleep();
void wakeSlave();

void notifyOperatingMode();

const char *getUnlockMethodName();

void notifyOperatingMode() {

  switch (operatingMode) {

    case MODE_NORMAL:
      Serial.println(F("@MASTER:MODE:NORMAL"));
      break;

    case MODE_MAINTENANCE:
      Serial.println(F("@MASTER:MODE:MAINTENANCE"));
      break;

    case MODE_SLEEP:
      Serial.println(F("@MASTER:MODE:SLEEP"));
      break;

    default:
      break;
  }
}

void sendOperatingStatus() {

  switch (operatingMode) {

    case MODE_NORMAL:
      Serial.println("@MASTER:STATUS:NORMAL");
      break;

    case MODE_MAINTENANCE:
      Serial.println("@MASTER:STATUS:MAINTENANCE");
      break;

    case MODE_SLEEP:
      Serial.println("@MASTER:STATUS:SLEEP");
      break;

    default:
      Serial.println("@MASTER:STATUS:UNKNOWN");
      break;
  }
}

void sendActuatorCommand(const char *command) {
  Serial.println(command);
}

const char *getUnlockMethodName() {

  switch (lastUnlockMethod) {

    case METHOD_RFID:
      return "rfid";

    case METHOD_COURIER:
      return "courier";

    case METHOD_PASSCODE:
      return "passcode";

    case METHOD_REMOTE:
      return "remote";

    default:
      return "unknown";
  }
}

// DOOR EVENT
void sendDoorEvent(const char *eventType) {

  Serial.print(F("{\"type\":\"door_event\",\"event_type\":\""));
  Serial.print(eventType);

  Serial.print(F("\",\"method\":\""));
  Serial.print(getUnlockMethodName());

  Serial.println(F("\"}"));
}

// SOLENOID CONTROL
void setSolenoidLocked(bool locked) {

  if (locked) {

    // Send LOCK only when transitioning from unlocked.
    if (!solenoidLocked) {

      sendActuatorCommand("@ACT:LOCK");
    }

    solenoidLocked = true;

    autoLockActive = false;
    unlockStartedAt = 0;

  } else {

    // Send UNLOCK only when transitioning from locked.
    if (solenoidLocked) {

      sendActuatorCommand("@ACT:UNLOCK");
    }

    solenoidLocked = false;

    // Always restart the safety timer.
    unlockStartedAt = millis();
    autoLockActive = true;
  }
}

// AUTOMATIC LOCK TIMER
void updateAutoLock() {

  if (solenoidLocked || !autoLockActive) {
    return;
  }

  if (millis() - unlockStartedAt >= AUTO_LOCK_DURATION) {

    setSolenoidLocked(true);

    // The timeout has completed.
    lastUnlockMethod = METHOD_NONE;
  }
}

// SETUP
void setup() {

  // Hardware UART for ESP-01S.
  Serial.begin(SERIAL_BAUD);

  // Software UART for slave Pro Mini.
  slaveLink.begin(SERIAL_BAUD);
  slaveLink.listen();

  initializeSensors();

  pinMode(LED_PIN, OUTPUT);
  pinMode(SLAVE_LED_PIN, OUTPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  // Master starts awake. Slave indicator waits for its first heartbeat.
  digitalWrite(LED_PIN, HIGH);
  digitalWrite(SLAVE_LED_PIN, LOW);

  slaveAwake = false;
  lastHeartbeat = millis();

  EIFR = bit(INTF1);
  attachInterrupt(
    digitalPinToInterrupt(BUTTON_PIN),
    buttonISR,
    CHANGE
  );

  // Allow ESP-01S to initialize, then synchronize its Master sleep state.
  delay(4000);
  Serial.println("@MASTER:AWAKE");
  Serial.flush();

  // Buzzer to
  pinMode(A4, OUTPUT);
  digitalWrite(A4, LOW);
}

// MAIN LOOP
void loop() {

  updateModeIndicators();
  // Receive Slave messages, including its periodic @SLAVE:AWAKE heartbeat.
  pollSlaveLink();

  // Maintain the Slave heartbeat indicator.
  checkSlaveHeartbeat();

  // Process button release events.
  checkButton();

  // Enter power-down only after the awake-to-sleep button release.
  if (operatingMode == MODE_SLEEP && !wokeFromSleep) {
    enterSleep();
    return;
  }

  // While the wake button is still held, do not resume normal operations.
  if (wokeFromSleep) {
    return;
  }

  pollESPLink();
  updateParcelTimeout();

  updateSensors();

  // Check timeout independently of door state.
  updateAutoLock();
}

// SLAVE SOFTWARE UART RECEIVER
void pollSlaveLink() {

  while (slaveLink.available()) {

    char received = slaveLink.read();

    if (received == '\n') {

      slaveRxBuffer[slaveRxIndex] = '\0';

      if (slaveRxIndex > 0) {
        handleSlaveMessage(slaveRxBuffer);
      }

      slaveRxIndex = 0;
    }

    else if (received != '\r') {

      if (slaveRxIndex < SLAVE_BUFFER_SIZE - 1) {
        slaveRxBuffer[slaveRxIndex++] = received;
      } else {
        // Discard oversized messages.
        slaveRxIndex = 0;
      }
    }
  }
}

// SLAVE MESSAGE HANDLER
void handleSlaveMessage(const char *message) {

  // Slave periodic heartbeat.
  if (strcmp(message, "@SLAVE:AWAKE") == 0) {
    const bool wasAsleep = !slaveAwake;
    lastHeartbeat = millis();
    slaveAwake = true;
    digitalWrite(SLAVE_LED_PIN, HIGH);

    if (wasAsleep) {
      Serial.println("@MASTER:SLAVE_AWAKE");
    }
    return;
  }

  // Actuator acknowledgements
  if (strncmp(message, "@SLAVE:", 7) == 0) {
    if (strcmp(message, "@SLAVE:READY") == 0 && pairingStatusKnown) {
      sendActuatorCommand(devicePaired ? "@ACT:PAIRED" : "@ACT:UNPAIRED");
    }
    return;
  }

  // Forward four-digit pairing code to the ESP-01S.
  if (strncmp(message, "@PAIR:", 6) == 0) {
    if (devicePaired) {
      sendActuatorCommand("@ACT:PAIRED");
      return;
    }

    if (strlen(message) != 10) {
      sendActuatorCommand("@ACT:PAIR_INVALID");
      return;
    }

    for (byte i = 6; i < 10; i++) {
      if (message[i] < '0' || message[i] > '9') {
        sendActuatorCommand("@ACT:PAIR_INVALID");
        return;
      }
    }

    sendActuatorCommand("@ACT:PAIR_RX");
    Serial.println(message);
    return;
  }

  // Forward keypad submission to ESP-01S for validation.
  if (strncmp(message, "@PARCEL:", 8) == 0) {
    if (!devicePaired) {
      sendActuatorCommand("@ACT:UNPAIRED");
      return;
    }

    if (parcelValidationPending) {
      sendActuatorCommand("@ACT:BUSY");
      return;
    }

    if (!isWellFormedParcelMessage(message)) {
      rejectCourierParcel();
      return;
    }

    if (!doorClosed) {
      sendActuatorCommand("@ACT:DOOR_NOT_CLOSED");
      return;
    }

    // Confirm that the master received the keypad submission.
    sendActuatorCommand("@ACT:PARCEL_RX");

    // Forward the original parcel line to the ESP-01S.
    Serial.println(message);

    parcelValidationPending = true;
    parcelRequestStartedAt = millis();
  }
}

// Check only the message structure here. The ESP performs all ID validation.
bool isWellFormedParcelMessage(const char *message) {

  if (strncmp(message, "@PARCEL:", 8) != 0) {
    return false;
  }

  const size_t length = strlen(message);
  if (length < 15 || length > 30 || message[9] != ':') {
    return false;
  }

  char courierCode = message[8];
  if (courierCode != 'A' && courierCode != 'B' && courierCode != 'C') {
    return false;
  }

  const size_t trackingLength = length - 10;
  if (trackingLength < 5 || trackingLength > 20) {
    return false;
  }

  for (size_t i = 10; i < length; i++) {
    if (message[i] < '0' || message[i] > '9') {
      return false;
    }
  }

  return true;
}

// ESP-01S HARDWARE UART RECEIVER
void pollESPLink() {

  while (Serial.available()) {

    char received = (char)Serial.read();

    if (received == '\r') {
      continue;
    }

    if (received == '\n') {

      espRxBuffer[espRxIndex] = '\0';

      if (espRxIndex > 0) {
        handleESPMessage(espRxBuffer);
      }

      espRxIndex = 0;
      continue;
    }

    if (espRxIndex < ESP_BUFFER_SIZE - 1) {
      espRxBuffer[espRxIndex++] = received;
    } else {
      // Discard an oversized or malformed ESP response.
      espRxIndex = 0;
    }
  }
}

void handleESPMessage(const char *message) {

  if(strcmp(message, "@ESP:STATUS?") == 0){
    sendOperatingStatus();
    return;
  }

  if (strcmp(message, "@ESP:PAIRED") == 0) {
    const bool changed = !pairingStatusKnown || !devicePaired;
    pairingStatusKnown = true;
    devicePaired = true;
    if (changed) sendActuatorCommand("@ACT:PAIRED");
    return;
  }

  if (strcmp(message, "@ESP:UNPAIRED") == 0) {
    const bool changed = !pairingStatusKnown || devicePaired;
    pairingStatusKnown = true;
    devicePaired = false;
    if (changed) sendActuatorCommand("@ACT:UNPAIRED");
    return;
  }

  if (strcmp(message, "@ESP:PAIR_INVALID") == 0) {
    sendActuatorCommand("@ACT:PAIR_INVALID");
    return;
  }

  if (strcmp(message, "@ESP:PAIR_ERROR") == 0) {
    sendActuatorCommand("@ACT:PAIR_ERROR");
    return;
  }

  // REMOTE OPERATING MODE
  if (strncmp(message, "@ESP:SET_MODE:", 14) == 0) {

    const char *mode = message + 14;

    if (strcmp(mode, "NORMAL") == 0) {

      operatingMode = MODE_NORMAL;
      wokeFromSleep = false;
      sleepCommandSent = false;

    } else if (strcmp(mode, "MAINTENANCE") == 0) {

      operatingMode = MODE_MAINTENANCE;
      lastMaintenanceBlink = millis();
      maintenanceLedState = false;

    } else if (strcmp(mode, "SLEEP") == 0) {

      operatingMode = MODE_SLEEP;

    } else {
      return;
    }

    notifyOperatingMode();
    return;
  }
  
  if (strcmp(message, "@ESP:LOCK") == 0) {
    lastUnlockMethod = METHOD_REMOTE;
    setSolenoidLocked(true);
    return;
  }

  if (strcmp(message, "@ESP:UNLOCK") == 0) {
    lastUnlockMethod = METHOD_REMOTE;
    setSolenoidLocked(false);
    return;
  }

  // ESP owns the scheduled 3-minute timer and requests ordinary snapshots.
  if (strcmp(message, "@ESP:TELEMETRY_TICK") == 0) {
    sendRawData();
    return;
  }

  // ESP-01S requests an immediate sensor snapshot for a frontend refresh.
  static const char requestPrefix[] = "@ESP:TELEMETRY_REQUEST:";

  if (strncmp(message, requestPrefix, sizeof(requestPrefix) - 1) == 0) {
    const char *requestId = message + sizeof(requestPrefix) - 1;

    if (isValidRequestId(requestId)) {
      sendRawData(requestId);
    }

    return;
  }

  if (!parcelValidationPending) {
    return;
  }

  if (strcmp(message, "@ESP:VALID") == 0) {

    parcelValidationPending = false;

    // Recheck the door state before granting access.
    if (!doorClosed) {
      sendActuatorCommand("@ACT:DOOR_NOT_CLOSED");
      return;
    }

    lastUnlockMethod = METHOD_COURIER;
    setSolenoidLocked(false);
    return;
  }

  if (strcmp(message, "@ESP:INVALID") == 0) {

    parcelValidationPending = false;
    rejectCourierParcel();
    return;
  }

  if (strcmp(message, "@ESP:ERROR") == 0) {

    parcelValidationPending = false;
    sendActuatorCommand("@ACT:ESP_ERROR");
    return;
  }
}

void updateParcelTimeout() {

  if (!parcelValidationPending) {
    return;
  }

  if (millis() - parcelRequestStartedAt >= ESP_RESPONSE_TIMEOUT) {

    parcelValidationPending = false;
    sendActuatorCommand("@ACT:ESP_TIMEOUT");
  }
}

void rejectCourierParcel() {

  sendActuatorCommand("@ACT:REJECT");
}

// BUTTON INTERRUPT
void buttonISR() {
  buttonInterrupt = true;
}

// SLAVE HEARTBEAT MONITOR
void checkSlaveHeartbeat() {

  if (!slaveAwake) {
    digitalWrite(SLAVE_LED_PIN, LOW);
    return;
  }

  if (millis() - lastHeartbeat >= HEARTBEAT_TIMEOUT) {
    slaveAwake = false;
    digitalWrite(SLAVE_LED_PIN, LOW);
  }
}

// WAKE SLAVE THROUGH A3
// Master A3 temporarily drives Slave D2 / INT0 LOW.
void wakeSlave() {

  // Wait for an actual heartbeat before indicating that the Slave is awake.
  slaveAwake = false;
  digitalWrite(SLAVE_LED_PIN, LOW);

  slaveRxIndex = 0;
  slaveRxBuffer[0] = '\\0';

  // Stop SoftwareSerial before taking control of A3.
  slaveLink.end();

  // A3 temporarily becomes an output.
  // Pull Slave D2 LOW to trigger its INT0 wake interrupt.
  pinMode(SLAVE_RX_PIN, OUTPUT);
  digitalWrite(SLAVE_RX_PIN, LOW);

  unsigned long pulseStart = micros();
  while (micros() - pulseStart < WAKE_PULSE_US) {
    // Hold wake line LOW for 20 ms.
  }

  // Release the line and let the pull-up bring it HIGH.
  pinMode(SLAVE_RX_PIN, INPUT_PULLUP);
  delayMicroseconds(500);

  // Restore SoftwareSerial reception immediately.
  slaveLink.begin(SERIAL_BAUD);
  slaveLink.listen();

  // Reset heartbeat timer. LED remains OFF until @SLAVE:AWAKE arrives.
  lastHeartbeat = millis();
}

// ENTER POWER-DOWN SLEEP
void enterSleep() {

  // Mark Slave unavailable while the Master is entering sleep.
  slaveAwake = false;
  digitalWrite(SLAVE_LED_PIN, LOW);

  // Notify ESP before the Master UART becomes unavailable.
  if (!sleepCommandSent) {
    Serial.println("@MASTER:SLEEP");
    Serial.flush();

    // Report the actuator Slave state to the ESP, then command it to sleep.
    Serial.println("@MASTER:SLAVE_SLEEP");
    Serial.println("@ACT:SLEEP");
    Serial.flush();

    sleepCommandSent = true;
  }

  // Stop SoftwareSerial reception while sleeping.
  slaveLink.end();

  // Master status LED OFF.
  digitalWrite(LED_PIN, LOW);

  // Detach normal CHANGE interrupt before configuring LOW wake interrupt.
  detachInterrupt(digitalPinToInterrupt(BUTTON_PIN));

  byte oldADCSRA = ADCSRA;
  ADCSRA = 0;
  power_adc_disable();

  set_sleep_mode(SLEEP_MODE_PWR_DOWN);

  noInterrupts();
  EIFR = bit(INTF1);
  sleep_enable();
  attachInterrupt(
    digitalPinToInterrupt(BUTTON_PIN),
    buttonISR,
    LOW
  );
  sleep_bod_disable();
  interrupts();

  sleep_cpu();

  // Execution resumes here after the button pulls D3 LOW.
  sleep_disable();
  detachInterrupt(digitalPinToInterrupt(BUTTON_PIN));

  power_adc_enable();
  ADCSRA = oldADCSRA;

  // Master has woken. Wait for button release before resuming normal work.
  wokeFromSleep = true;
  buttonInterrupt = false;

  // Re-attach CHANGE interrupt to catch the button release.
  EIFR = bit(INTF1);
  attachInterrupt(
    digitalPinToInterrupt(BUTTON_PIN),
    buttonISR,
    CHANGE
  );

  // Master status LED ON.
  digitalWrite(LED_PIN, HIGH);

  // Hardware UART is available again after wake.
  Serial.println("@MASTER:AWAKE");
  Serial.flush();

  // Wake the Slave through the A3-to-D2 pulse.
  wakeSlave();
}

// BUTTON HANDLING
void checkButton() {

  if (!buttonInterrupt) {
    return;
  }

  buttonInterrupt = false;

  // Ignore the press edge; wait for release to HIGH.
  if (digitalRead(BUTTON_PIN) != HIGH) {
    return;
  }

  unsigned long debounceStart = millis();

  while (millis() - debounceStart < SLEEP_DEBOUNCE) {

  }

  if (digitalRead(BUTTON_PIN) != HIGH) {
    return;
  }

  // Advance to the next operating mode.
  operatingMode = (OperatingMode)(
    (operatingMode + 1) % MODE_COUNT
  );

  notifyOperatingMode();

  // Reset maintenance blinking timer when entering maintenance.
  if (operatingMode == MODE_MAINTENANCE) {
    lastMaintenanceBlink = millis();
    maintenanceLedState = false;
    sendOperatingStatus();
  }

  // Reset sleep-related state when returning to NORMAL.
  if (operatingMode == MODE_NORMAL) {
    wokeFromSleep = false;
    sleepCommandSent = false;
  }
}

// SENSOR INITIALIZATION
void initializeSensors() {
  loadCell.begin(true);
  rfidReader.begin();
  doorSensor.begin();
  ultrasonic.begin();

  // Initialize the application-level door state without generating an event.
  doorClosed = doorSensor.isClosed();
}

// SENSOR UPDATE
void updateSensors() {
  const DoorTransition transition = doorSensor.update();

  if (transition == DOOR_OPENED) {
    doorClosed = false;
    sendDoorEvent("opened");

    if (!solenoidLocked) {
      setSolenoidLocked(true);
    }
  }
  else if (transition == DOOR_CLOSED) {
    doorClosed = true;
    sendDoorEvent("closed");

    // End the previous access event.
    lastUnlockMethod = METHOD_NONE;
  }

  // RFIDReader handles card reading and whitelist matching internally.
  if (rfidReader.pollAuthorizedCard()) {
    lastUnlockMethod = METHOD_RFID;

    if (doorClosed) {
      setSolenoidLocked(false);
    }
  }
}

// TELEMETRY
bool isValidRequestId(const char *requestId) {

  if (!requestId || !requestId[0]) {
    return false;
  }

  size_t length = strlen(requestId);

  // PostgreSQL bigint can contain up to 19 positive decimal digits.
  if (length > 19) {
    return false;
  }

  for (size_t i = 0; i < length; i++) {
    if (requestId[i] < '0' || requestId[i] > '9') {
      return false;
    }
  }

  return true;
}

void sendRawData(const char *requestId = nullptr) {

  bool hx711Ready = loadCell.isReady();

  long hx711Raw = 0;
  long hx711Offset = 0;

  if (hx711Ready) {
    hx711Raw = loadCell.readRaw();
    hx711Offset = loadCell.getOffset();
  }

  unsigned long echoDuration = ultrasonic.readEchoDuration();

  int reedRaw = doorSensor.readRaw();

  Serial.print(F("{\"type\":\"raw_sensor_data\""));

  // Optional request ID.
  if (isValidRequestId(requestId)) {
    Serial.print(F(",\"request_id\":"));
    Serial.print(requestId);
  }

  // Ultrasonic raw duration.
  Serial.print(F(",\"raw_ultrasonic_us\":"));

  if (echoDuration > 0) {
    Serial.print(echoDuration);
  } else {
    Serial.print(F("null"));
  }

  // HX711 raw reading.
  Serial.print(F(",\"raw_loadcell\":"));

  if (hx711Ready) {
    Serial.print(hx711Raw);
  } else {
    Serial.print(F("null"));
  }

  // HX711 tare offset.
  Serial.print(F(",\"raw_loadcell_offset\":"));

  if (hx711Ready) {
    Serial.print(hx711Offset);
  } else {
    Serial.print(F("null"));
  }

  // Raw reed switch level.
  Serial.print(F(",\"reed_switch\":\""));
  Serial.print(reedRaw == HIGH ? F("HIGH") : F("LOW"));
  Serial.print(F("\""));

  // Debounced door state.
  Serial.print(F(",\"door_closed\":"));
  Serial.print(doorClosed ? F("true") : F("false"));

  // Logical solenoid state.
  Serial.print(F(",\"solenoid_locked\":"));
  Serial.print(solenoidLocked ? F("true") : F("false"));

  // Master status.
  Serial.print(F(",\"master_status\":\"AWAKE\""));

  // Slave status.
  Serial.print(F(",\"slave_status\":\""));
  Serial.print(slaveAwake ? F("AWAKE") : F("ASLEEP"));
  Serial.print(F("\""));

  // End JSON object and transmit newline.
  Serial.println(F("}"));
}

void updateModeIndicators() {

  if (operatingMode == MODE_SLEEP) {

    digitalWrite(LED_PIN, LOW);
    digitalWrite(SLAVE_LED_PIN, LOW);

    return;
  }

  if (operatingMode == MODE_MAINTENANCE) {

    unsigned long now = millis();

    if (now - lastMaintenanceBlink >= MAINTENANCE_BLINK_INTERVAL) {

      lastMaintenanceBlink = now;
      maintenanceLedState = !maintenanceLedState;
    }

    digitalWrite(LED_PIN, maintenanceLedState ? HIGH : LOW);
    digitalWrite(SLAVE_LED_PIN, maintenanceLedState ? HIGH : LOW);

    return;
  }

  // NORMAL MODE
  digitalWrite(LED_PIN, HIGH);
  digitalWrite(SLAVE_LED_PIN, slaveAwake ? HIGH : LOW);
}