#include "AppState.h"

WiFiClient mqttPlainClient;
PubSubClient mqttClient(mqttPlainClient);
ESP8266WebServer server(80);

unsigned long lastMQTTReconnect = 0;
unsigned long lastMQTTStatus = 0;
unsigned long lastMaintenancePublish = 0;
unsigned long lastStatusQuery = 0;
bool maintenanceStreaming = false;
String latestRawSensorJSON;
bool remoteLockState = true;

OperatingMode masterMode = MODE_NORMAL;
bool masterModeKnown = false;

char activeSleepEventId[21] = {0};
bool sleepStartPending = false;
bool sleepWakePending = false;
unsigned long lastSleepEventRetry = 0;

String lastHttpResponse;
String serialLine;

SavedConfig config;
CachedDelivery deliveries[MAX_CACHED_DELIVERIES];
uint8_t cachedDeliveryCount = 0;

bool portalStarted = false;
bool wifiWasConnected = false;
bool hasSuccessfulDeliveryFetch = false;
bool deliveryCacheTruncated = false;

bool pairingStatusKnown = false;
bool devicePaired = false;
unsigned long lastPairingStatusPoll = 0;
bool hasAttemptedPairingStatusPoll = false;

char pendingTelemetryRequestId[21] = {0};

unsigned long lastRegistrationAttempt = 0;
unsigned long lastWiFiAttempt = 0;
unsigned long lastDeliveryFetch = 0;
unsigned long lastTelemetryRequestPoll = 0;
bool hasAttemptedTelemetryRequestPoll = false;

unsigned long lastDeliveryFetchAttempt = 0;
bool hasAttemptedDeliveryFetch = false;

unsigned long lastScheduledTelemetryAt = 0;

bool masterSleeping = false;
bool telemetryRequestDispatched = false;
bool wakeTelemetryPending = false;
