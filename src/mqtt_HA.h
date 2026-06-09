#ifndef MQTT_HA_H
#define MQTT_HA_H
#include <Arduino.h>
#define REMOTE_OUTLET_IP_TOPIC "esp32/5-button-remote-outlet/ip"
#define IP_BROADCAST_INTERVAL_MS (60 * 1000)
#define MQTT_PERIODIC_RESUBSCRIBE_MS (60 * 1000)

// Configure MQTT broker and credentials (call after loading config).
void mqttSetup(const char* brokerIP, uint16_t port, const char* clientID,
               const char* username, const char* password);

// Set topic base for publishing (e.g. "home/sensors/pwm_controller").
void mqttSetTopicBase(const char* topicBase);

// Connect to MQTT broker. Returns true if connected.
bool mqttConnect();

// Returns true if MQTT client is currently connected to the broker.
bool mqttIsConnected();

// Call from loop() to process incoming messages and keep connection alive.
void mqttLoop();

// Call from loop() when WiFi connected. Broadcasts IP to MQTT every 1 minute (or immediately if force is true).
void mqttBroadcastIpIfDue(bool force = false);

// Publish a string payload to a topic. Reconnects if needed. Returns true if published.
bool mqttPublish(const char* payload, const char* topic);

// Millis of last successful publish (for scan interval).
unsigned long mqttGetLastPublishMillis();

// Callback when a message is received: void callback(char* topic, byte* payload, unsigned int length)
// payload is not null-terminated; use length to read the bytes.
void mqttSetCallback(void (*callback)(char* topic, byte* payload, unsigned int length));

// Subscribe to a topic. Returns true if subscribed. Call mqttLoop() in loop() to receive messages.
bool mqttSubscribe(const char* topic);

#endif // MQTT_HA_H
