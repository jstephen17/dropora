#pragma once
#include <Arduino.h>

// Dropora ESP-01S configuration.

static const char API_HOST[] = "dropora-api.onrender.com";
static const uint16_t API_PORT = 443;
static const char REGISTER_PATH[] = "/api/locker/register";
static const char PAIR_PATH[] = "/api/locker/pair";
static const char TELEMETRY_PATH[] = "/api/telemetry";
static const char DEVICE_UUID[] = "104aaca8-9f9b-454a-aa2a-dbfaec436717";

static const char AP_SSID[] = "Dropora-Setup";
static const char AP_PASSWORD[] = "dropora123";

static const uint32_t REGISTRATION_RETRY_MS = 60000UL;
static const uint32_t WIFI_RETRY_MS = 15000UL;
static const uint32_t DELIVERY_FETCH_INTERVAL_MS = 30000UL;
static const uint32_t TELEMETRY_REQUEST_POLL_INTERVAL_MS = 15000UL;
static const uint32_t PAIRING_STATUS_POLL_INTERVAL_MS = 30000UL;
static const uint32_t STATUS_QUERY_RETRY_MS = 5000UL;

// HTTPClient response/read timeout and BearSSL client stream timeout.
static const uint16_t HTTP_READ_TIMEOUT_MS = 8000;

static const size_t SERIAL_LINE_MAX = 300;
static const uint8_t MAX_CACHED_DELIVERIES = 10;
static const size_t DELIVERY_JSON_CAPACITY = 4096;

// MQTT CONFIGURATION
static const char MQTT_HOST[] = "maqiatto.com";
static const uint16_t MQTT_PORT = 1883;

static const char MQTT_USERNAME[] =
  "2023302556@pampangastateu.edu.ph";

static const char MQTT_PASSWORD[] =
  "17Asuk4_KannaH";

static const char MQTT_DEVICE[] =
  "2023302556@pampangastateu.edu.ph";

static const char TOPIC_MAINTENANCE_REQ[] =
  "2023302556@pampangastateu.edu.ph/maintenance_req";

static const char TOPIC_REMOTE_REQ[] =
  "2023302556@pampangastateu.edu.ph/remote_req";

static const char TOPIC_STATUS_REQ[] =
  "2023302556@pampangastateu.edu.ph/status_req";

static const char TOPIC_MAINTENANCE_RES[] =
  "2023302556@pampangastateu.edu.ph/maintenance_res";

static const char TOPIC_REMOTE_RES[] =
  "2023302556@pampangastateu.edu.ph/remote_res";

static const char TOPIC_STATUS_RES[] =
  "2023302556@pampangastateu.edu.ph/status_res";

// MQTT timing
static const uint32_t MQTT_RECONNECT_INTERVAL_MS = 10000UL;
static const uint32_t MQTT_STATUS_INTERVAL_MS = 15000UL;
static const uint32_t MAINTENANCE_STREAM_INTERVAL_MS = 500UL;

static const uint32_t SLEEP_EVENT_RETRY_INTERVAL_MS = 15000UL;

static const uint32_t SCHEDULED_TELEMETRY_INTERVAL_MS = 180000UL;
