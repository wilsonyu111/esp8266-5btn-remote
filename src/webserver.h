#ifndef MQTT_HA_WEBSERVER_H
#define MQTT_HA_WEBSERVER_H

#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include <ESP8266WiFi.h>
#include <LittleFS.h>
#include <ESP.h>
#include <Preferences.h>

// Initialize the async web server
// port: TCP port to listen on (default: 80)
void initWebServer(uint16_t port = 80);

// Start the web server (call after WiFi is connected)
void startWebServer();

// Stop the web server
void stopWebServer();
void startApServer();

#endif