#include <Arduino.h>
#include <Wire.h>
#include <PCF8575.h>
#include <ESP8266WiFi.h>
#include <Preferences.h>
#include "mqtt_HA.h"
#include "webserver.h"
#include "processQueue.h"
#include "messageQueue.h"

// I2C for PCF8575 (ESP8266)
#define I2C_SDA_PIN 4
#define I2C_SCL_PIN 5

// PCF8575 I2C address (default)
#define PCF8575_ADDRESS 0x20

PCF8575 pcf8575(PCF8575_ADDRESS);

#define WIFI_CONNECT_TIMEOUT_MS 15000      // 15 seconds
#define WIFI_RECONNECT_INTERVAL_MS 30000   // Try to reconnect to saved WiFi every 30 seconds

// Required by webserver (reads/writes WiFi & MQTT config)
Preferences preferences;

// Loaded from Preferences in loadPreferences()
bool wifiEnabled = true;   // Only connect to WiFi if true
String wifiSSID = "";
String wifiPassword = "";
String mqttBrokerIP = "";
uint16_t mqttBrokerPort = 1883;
String mqttClientID = "";
String mqttUsername = "";
String mqttPassword = "";
String mqttTopicBase = "";

void loadPreferences() {
    preferences.begin("settings", true);  // read-only
    wifiEnabled = preferences.getBool("wifi_enabled", true);
    wifiSSID = preferences.getString("ssid", "");
    wifiPassword = preferences.getString("pass", "");
    mqttBrokerIP = preferences.getString("broker_ip", "");
    mqttBrokerPort = preferences.getString("port", "1883").toInt();
    mqttClientID = preferences.getString("client_id", "");
    mqttUsername = preferences.getString("username", "");
    mqttPassword = preferences.getString("password", "");
    mqttTopicBase = preferences.getString("topic_base", "");
    preferences.end();
}

void setup() {
    Serial.begin(9600);
    delay(1000);

    // PCF8575: I2C and outputs
    Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
    if (!pcf8575.begin()) {
        Serial.println("PCF8575 not found. Check wiring and address.");
    } else {
        Serial.println("PCF8575 initialized.");
        // Set all outputs OFF (inverted: HIGH = OFF)
        pcf8575.write(OUT_0,  PCF_OUT_OFF);
        pcf8575.write(OUT_1,  PCF_OUT_OFF);
        pcf8575.write(OUT_2,  PCF_OUT_OFF);
        pcf8575.write(OUT_3,  PCF_OUT_OFF);
        pcf8575.write(OUT_8,  PCF_OUT_OFF);
        pcf8575.write(OUT_9,  PCF_OUT_OFF);
        pcf8575.write(OUT_10, PCF_OUT_OFF);
        pcf8575.write(OUT_11, PCF_OUT_OFF);
        pcf8575.write(OUT_12, PCF_OUT_OFF);
        pcf8575.write(OUT_13, PCF_OUT_OFF);
    }

    loadPreferences();
    queueInit();

    if (wifiEnabled && wifiSSID.length() > 0) {
        WiFi.mode(WIFI_STA);
        WiFi.begin(wifiSSID.c_str(), wifiPassword.c_str());
        Serial.print("Connecting to WiFi: ");
        Serial.print(wifiSSID);
        unsigned long start = millis();
        while (WiFi.status() != WL_CONNECTED && (millis() - start < WIFI_CONNECT_TIMEOUT_MS)) {
            delay(500);
            Serial.print(".");
        }
        Serial.println();

        if (WiFi.status() == WL_CONNECTED) {
            Serial.print("WiFi connected. IP: ");
            Serial.println(WiFi.localIP());

            initWebServer(80);
            startWebServer();

            mqttSetup(mqttBrokerIP.c_str(), mqttBrokerPort, mqttClientID.c_str(), mqttUsername.c_str(), mqttPassword.c_str());
            if (mqttClientID.length() > 0 && mqttConnect()) {
                Serial.println("MQTT connected");
                mqttBroadcastIpIfDue(true);
                if (mqttSubscribe(REMOTE_OUTLET_ACTION)) {
                    Serial.print("Subscribed to ");
                    Serial.println(REMOTE_OUTLET_ACTION);
                } else {
                    Serial.println("Subscribe failed");
                }
            } else {
                Serial.println("MQTT connection failed or no client ID");
            }
        } else {
            Serial.println("WiFi connection failed. Starting Access Point for configuration.");
            startApServer();
        }
    } else {
        if (!wifiEnabled) {
            Serial.println("WiFi is set to Off. Starting Access Point for configuration.");
        } else {
            Serial.println("No WiFi credentials in Preferences. Starting Access Point for configuration.");
        }
        startApServer();
    }
}

void loop() {
    static bool apLaunchedForDisconnect = false;
    static unsigned long lastReconnectAttempt = 0;

    static bool mqttSubscribed = false;
    if (WiFi.status() == WL_CONNECTED) {
        if (!mqttIsConnected()) {
            mqttSubscribed = false;
        }
        mqttLoop();
        if (!mqttSubscribed && mqttClientID.length() > 0) {
            if (mqttSubscribe(REMOTE_OUTLET_ACTION)) {
                Serial.print("Subscribed to ");
                Serial.println(REMOTE_OUTLET_ACTION);
                mqttSubscribed = true;
            }
        }
        if (apLaunchedForDisconnect && WiFi.getMode() == WIFI_AP_STA) {
            WiFi.softAPdisconnect(true);
            WiFi.mode(WIFI_STA);
            apLaunchedForDisconnect = false;
            Serial.println("Access Point stopped, STA only.");
        }
    
    } else {
        mqttSubscribed = false;
        if (!apLaunchedForDisconnect) {
            apLaunchedForDisconnect = true;
            Serial.println("WiFi disconnected. Starting Access Point for configuration.");
            startApServer();
        }
        if (wifiEnabled && wifiSSID.length() > 0) {
            unsigned long now = millis();
            if (now - lastReconnectAttempt >= WIFI_RECONNECT_INTERVAL_MS) {
                lastReconnectAttempt = now;
                Serial.println("Attempting to reconnect to WiFi...");
                WiFi.begin(wifiSSID.c_str(), wifiPassword.c_str());
            }
        }
    }
    handleQueue();
}
