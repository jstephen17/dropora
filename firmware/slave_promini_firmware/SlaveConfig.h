#pragma once
#include <Arduino.h>

// Outputs
#define SOLENOID_PIN A1
#define RELAY2_PIN   A2
#define RELAY3_PIN   A3

// Master link: D2 is TX to Master A3. D10 RX is intentionally unused.
#define SERIAL_BAUD       9600
#define SOFTWARE_RX_PIN   10
#define SOFTWARE_TX_PIN   2

// Status LED and periodic heartbeat
#define LED_PIN                 13
#define BLINK_INTERVAL          600UL
#define AWAKE_INTERVAL          2000UL

// LCD
#define LCD_ADDRESS 0x27
#define LCD_COLUMNS 16
#define LCD_ROWS    2

// Keypad wiring
#define KEYPAD_ROWS 4
#define KEYPAD_COLS 4
extern byte KEYPAD_ROW_PINS[KEYPAD_ROWS];
extern byte KEYPAD_COL_PINS[KEYPAD_COLS];

// Entry and timeout limits
#define TRACKING_ID_MIN_LENGTH 5
#define TRACKING_ID_MAX_LENGTH 20
#define PAIR_CODE_LENGTH 4
#define RESULT_DISPLAY_MS 2200UL
#define ESP_RESPONSE_TIMEOUT 32000UL

// Hardware UART receive ring buffer
#define RX_BUFFER_SIZE 80
