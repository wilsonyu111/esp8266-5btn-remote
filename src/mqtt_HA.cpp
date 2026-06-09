#include "mqtt_HA.h"
#include "messageQueue.h"
#include "processQueue.h"
#include <ESP8266WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <Arduino.h>

static WiFiClient s_wifiClient;
static PubSubClient s_mqttClient(s_wifiClient);

static String s_brokerIP;
static uint16_t s_port = 1883;
static String s_clientID;
static String s_username;
static String s_password;
static String s_topicBase;
static unsigned long s_lastPublishMillis = 0;
static unsigned long s_lastIpBroadcastMillis = 0;
static unsigned long s_lastPeriodicResubscribeMs = 0;

static void onMqttMessage(char* topic, byte* payload, unsigned int length);

void mqttSetup(const char* brokerIP, uint16_t port, const char* clientID,
              const char* username, const char* password) {
    s_brokerIP = brokerIP;
    s_port = port;
    s_clientID = clientID ? clientID : "";
    s_username = username ? username : "";
    s_password = password ? password : "";
    s_mqttClient.setServer(s_brokerIP.c_str(), s_port);
    s_mqttClient.setCallback(onMqttMessage);
}

bool mqttConnect() {
    if (s_clientID.length() == 0) return false;
    return s_mqttClient.connect(s_clientID.c_str(), s_username.c_str(), s_password.c_str());
}

bool mqttIsConnected() {
    return s_mqttClient.connected();
}

void mqttLoop() {
    s_mqttClient.loop();
    if (WiFi.status() == WL_CONNECTED && !s_mqttClient.connected() && s_clientID.length() > 0) {
        mqttConnect();
    }
    if (WiFi.status() == WL_CONNECTED && s_mqttClient.connected() && s_clientID.length() > 0) {
        unsigned long now = millis();
        if (now - s_lastPeriodicResubscribeMs >= MQTT_PERIODIC_RESUBSCRIBE_MS) {
            s_lastPeriodicResubscribeMs = now;
            if (s_mqttClient.subscribe(REMOTE_OUTLET_ACTION)) {
                Serial.println("MQTT periodic resubscribe OK");
            } else {
                Serial.println("MQTT periodic resubscribe failed");
            }
        }
    }
    mqttBroadcastIpIfDue();
}

// Callback for received MQTT messages. Expects payload JSON: {"id":1, "action":"on"} or {"id":1, "action":"off"}.
static void onMqttMessage(char* topic, byte* payload, unsigned int length) {
    Serial.print("MQTT message [");
    Serial.print(topic);
    Serial.print("]: ");
    Serial.write(payload, length);
    Serial.println();

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, payload, length);
    if (err) {
        Serial.print("MQTT JSON parse error: ");
        Serial.println(err.c_str());
        return;
    }
    if (doc["id"].isNull() || doc["action"].isNull()) {
        Serial.println("MQTT message missing id or action");
        return;
    }
    int id = doc["id"].as<int>();
    const char* actionStr = doc["action"].as<const char*>();
    if (actionStr == nullptr) {
        return;
    }
    handleAction(id, String(actionStr));
}

void mqttSetCallback(void (*callback)(char* topic, byte* payload, unsigned int length)) {
    s_mqttClient.setCallback(callback);
}

bool mqttSubscribe(const char* topic) {
    if (WiFi.status() != WL_CONNECTED) {
        return false;
    }
    if (!s_mqttClient.connected()) {
        if (!mqttConnect()) {
            return false;
        }
    }
    return s_mqttClient.subscribe(topic);
}


bool mqttPublish(const char* payload, const char* topic) {
    if (WiFi.status() != WL_CONNECTED) {
        return false;
    }
    if (!s_mqttClient.connected()) {
        if (!mqttConnect()) {
            return false;
        }
    }
    bool ok = s_mqttClient.publish(topic, payload);
    if (ok) {
        s_lastPublishMillis = millis();
    }
    return ok;
}


unsigned long mqttGetLastPublishMillis() {
    return s_lastPublishMillis;
}

void mqttBroadcastIpIfDue(bool force) {
    if (WiFi.status() != WL_CONNECTED) {
        return;
    }
    if (!s_mqttClient.connected()) {
        if (!mqttConnect()) {
            return;
        }
    }
    unsigned long now = millis();
    if (force || (now - s_lastIpBroadcastMillis >= IP_BROADCAST_INTERVAL_MS)) {
        String ip = WiFi.localIP().toString();
        if (s_mqttClient.publish(REMOTE_OUTLET_IP_TOPIC, ip.c_str())) {
            s_lastIpBroadcastMillis = now;
        }
    }
}


