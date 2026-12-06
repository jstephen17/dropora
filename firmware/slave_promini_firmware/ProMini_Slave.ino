#include <Arduino.h>
#include <Wire.h>

#include "SlaveConfig.h"
#include "MasterLink.h"
#include "OutputController.h"
#include "LockerDisplay.h"
#include "KeypadWorkflow.h"
#include "StatusIndicator.h"
#include "SleepManager.h"
#include "MasterCommandHandler.h"

MasterLink masterLink(SOFTWARE_RX_PIN, SOFTWARE_TX_PIN);
OutputController outputs(SOLENOID_PIN, RELAY2_PIN, RELAY3_PIN);
LockerDisplay display(LCD_ADDRESS, LCD_COLUMNS, LCD_ROWS);
KeypadWorkflow keypadWorkflow(display, masterLink);
StatusIndicator statusLed(LED_PIN, BLINK_INTERVAL, AWAKE_INTERVAL);
SleepManager sleepManager(masterLink, outputs, SOFTWARE_TX_PIN);
MasterCommandHandler commandHandler(masterLink, outputs, keypadWorkflow, sleepManager);

static char commandBuffer[RX_BUFFER_SIZE];
static uint8_t commandLength = 0;

static void resetCommandBuffer() {
    commandLength = 0;
    commandBuffer[0] = '\0';
}

static void processMasterInput() {
    if (masterLink.takeReceiveOverflow()) resetCommandBuffer();

    char received;
    while (masterLink.readCommandByte(received)) {
        if (received == '\r') continue;

        if (received == '\n') {
            if (commandLength > 0) {
                commandBuffer[commandLength] = '\0';
                commandHandler.process(commandBuffer);
                resetCommandBuffer();
            }
            continue;
        }

        if (commandLength < RX_BUFFER_SIZE - 1) {
            commandBuffer[commandLength++] = received;
        } else {
            resetCommandBuffer();
        }
    }
}

void setup() {
    outputs.begin();
    statusLed.begin();

    // D1 remains high-impedance; hardware UART transmitter is disabled
    // by HardwareUartReceiver.
    pinMode(1, INPUT);
    digitalWrite(1, LOW);

    masterLink.begin(SERIAL_BAUD);
    Wire.begin();
    display.begin();
    keypadWorkflow.begin();

    masterLink.sendLine("@SLAVE:READY");
}

void loop() {
    processMasterInput();

    statusLed.update();
    if (statusLed.awakeMessageDue()) {
        masterLink.sendLine("@SLAVE:AWAKE");
    }

    keypadWorkflow.update();
}
