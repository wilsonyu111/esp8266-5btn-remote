#include "webserver.h"
#include "messageQueue.h"
#include <LittleFS.h>
#include <Preferences.h>
#include <ESP8266WiFi.h>
#include <ESP.h>

// Web server instance
AsyncWebServer* server = nullptr;
uint16_t serverPort = 80;
bool routesRegistered = false;
extern Preferences preferences;  // Defined in main.cpp

// Initialize LittleFS
bool initLittleFS() {
    if (!LittleFS.begin()) {
        Serial.println("LittleFS Mount Failed");
        return false;
    }
    Serial.println("LittleFS Mounted Successfully");
    return true;
}

void initWebServer(uint16_t port) {
    serverPort = port;
    
    // Initialize LittleFS
    if (!initLittleFS()) {
        Serial.println("Failed to initialize LittleFS");
        return;
    }
    
    // Stop server if it's running
    if (server != nullptr) {
        server->end();
        delete server;
        server = nullptr;
        routesRegistered = false;
    }
    
    // Create new server instance
    server = new AsyncWebServer(serverPort);

    // Register routes only once
    if (!routesRegistered) {
        // Serve static files from LittleFS
        // Files should be in the root of LittleFS (main.html, style.css)
        server->on("/", HTTP_GET, [](AsyncWebServerRequest* request) {
            if (LittleFS.exists("/main.html")) {
                request->send(LittleFS, "/main.html", "text/html");
            } else {
                Serial.println("ERROR: main.html not found in LittleFS");
                request->send(404, "text/plain", "File not found: main.html. Please upload filesystem.");
            }
        });

        server->on("/style.css", HTTP_GET, [](AsyncWebServerRequest* request) {
            if (LittleFS.exists("/style.css")) {
                request->send(LittleFS, "/style.css", "text/css");
            } else {
                Serial.println("ERROR: style.css not found in LittleFS");
                request->send(404, "text/plain", "File not found: style.css");
            }
        });
        
        server->on("/main.html", HTTP_GET, [](AsyncWebServerRequest* request) {
            if (LittleFS.exists("/main.html")) {
                request->send(LittleFS, "/main.html", "text/html");
            } else {
                request->send(404, "text/plain", "File not found: main.html");
            }
        });

        server->on("/controller", HTTP_GET, [](AsyncWebServerRequest* request) {
            if (LittleFS.exists("/controller.html")) {
                request->send(LittleFS, "/controller.html", "text/html");
            } else {
                request->send(404, "text/plain", "File not found: controller.html");
            }
        });

        server->on("/controller.css", HTTP_GET, [](AsyncWebServerRequest* request) {
            if (LittleFS.exists("/controller.css")) {
                request->send(LittleFS, "/controller.css", "text/css");
            } else {
                request->send(404, "text/plain", "File not found: controller.css");
            }
        });

    // Get config endpoint - returns WiFi, MQTT, and plugs array [{id, alias, pin_number}, ...]
    server->on("/config", HTTP_GET, [](AsyncWebServerRequest *request){
        preferences.begin("settings", true);  // Read-only mode
        bool wifi_enabled = preferences.getBool("wifi_enabled", true);
        String ssid = preferences.getString("ssid", "");
        String pass = preferences.getString("pass", "");
        String mqtt_broker_ip = preferences.getString("broker_ip", "");
        String mqtt_port = preferences.getString("port", "");
        String mqtt_client_id = preferences.getString("client_id", "");
        String mqtt_username = preferences.getString("username", "");
        String mqtt_password = preferences.getString("password", "");
        String mqtt_topic_base = preferences.getString("topic_base", "");
        // Plugs: id 1-5 fixed, alias (max 50, default "1".."5"), pin_number (default 12)
        String plug_aliases[5];
        int plug_pins[5];
        for (int i = 0; i < 5; i++) {
            String keyAlias = "plug" + String(i + 1) + "_alias";
            String keyPin = "plug" + String(i + 1) + "_pin";
            plug_aliases[i] = preferences.getString(keyAlias.c_str(), String(i + 1));
            plug_pins[i] = preferences.getInt(keyPin.c_str(), 12);
        }
        preferences.end();
        
        String json = "{\"wifi_enabled\":" + String(wifi_enabled ? "true" : "false") + ",\"ssid\":\"" + ssid + "\",\"pass\":\"" + pass + 
                     "\",\"mqtt_broker_ip\":\"" + mqtt_broker_ip + 
                     "\",\"mqtt_port\":\"" + mqtt_port + 
                     "\",\"mqtt_client_id\":\"" + mqtt_client_id + 
                     "\",\"mqtt_username\":\"" + mqtt_username + 
                     "\",\"mqtt_password\":\"" + mqtt_password + 
                     "\",\"mqtt_topic_base\":\"" + mqtt_topic_base + "\",\"plugs\":[";
        for (int i = 0; i < 5; i++) {
            if (i > 0) json += ",";
            json += "{\"id\":" + String(i + 1) + ",\"alias\":\"" + plug_aliases[i] + "\",\"pin_number\":" + String(plug_pins[i]) + "}";
        }
        json += "]}";
        request->send(200, "application/json", json);
    });

    // Setting endpoint - saves WiFi and MQTT credentials
    server->on("/setting", HTTP_GET, [](AsyncWebServerRequest *request){
        if (request->hasParam("ssid") && request->hasParam("pass")) {
            preferences.begin("settings", false);  // Read-write mode
            
            // Save WiFi settings
            String ssid = request->getParam("ssid")->value();
            String pass = request->getParam("pass")->value();
            preferences.putString("ssid", ssid);
            preferences.putString("pass", pass);
            if (request->hasParam("wifi_enabled")) {
                String we = request->getParam("wifi_enabled")->value();
                preferences.putBool("wifi_enabled", (we == "on"));
            }
            
            // Save MQTT settings if provided
            if (request->hasParam("mqtt_broker_ip") && request->hasParam("mqtt_port") && 
                request->hasParam("mqtt_client_id") && request->hasParam("mqtt_username") && 
                request->hasParam("mqtt_password") && request->hasParam("mqtt_topic_base")) {
                
                preferences.putString("broker_ip", request->getParam("mqtt_broker_ip")->value());
                preferences.putString("port", request->getParam("mqtt_port")->value());
                preferences.putString("client_id", request->getParam("mqtt_client_id")->value());
                preferences.putString("username", request->getParam("mqtt_username")->value());
                preferences.putString("password", request->getParam("mqtt_password")->value());
                preferences.putString("topic_base", request->getParam("mqtt_topic_base")->value());
            }
            
            // Save plug alias and pin_number (id 1-5 fixed)
            for (int i = 1; i <= 5; i++) {
                String keyAlias = "plug" + String(i) + "_alias";
                String keyPin = "plug" + String(i) + "_pin";
                if (request->hasParam(keyAlias.c_str())) {
                    String alias = request->getParam(keyAlias.c_str())->value();
                    if (alias.length() > 50) alias = alias.substring(0, 50);
                    preferences.putString(keyAlias.c_str(), alias);
                }
                if (request->hasParam(keyPin.c_str())) {
                    int pin = request->getParam(keyPin.c_str())->value().toInt();
                    preferences.putInt(keyPin.c_str(), pin);
                }
            }
            
            preferences.end();
            
            request->send(200, "text/html", "<h1>Settings saved!</h1><p>WiFi, MQTT, and plug settings have been saved. Please restart the device.</p><a href='/'>Back</a>");
        } else {
            request->send(400, "text/html", "<h1>Error</h1><p>Missing required parameters (ssid, pass)</p><a href='/'>Back</a>");
        }
    });

    // Reset endpoint - clears all settings
    server->on("/reset", HTTP_GET, [](AsyncWebServerRequest *request){
        preferences.begin("settings", false);
        preferences.remove("wifi_enabled");
        preferences.remove("ssid");
        preferences.remove("pass");
        preferences.remove("broker_ip");
        preferences.remove("port");
        preferences.remove("client_id");
        preferences.remove("username");
        preferences.remove("password");
        preferences.remove("topic_base");
        preferences.remove("plug1_alias");
        preferences.remove("plug1_pin");
        preferences.remove("plug2_alias");
        preferences.remove("plug2_pin");
        preferences.remove("plug3_alias");
        preferences.remove("plug3_pin");
        preferences.remove("plug4_alias");
        preferences.remove("plug4_pin");
        preferences.remove("plug5_alias");
        preferences.remove("plug5_pin");
        preferences.end();
        
        request->send(200, "text/html", "<h1>Settings reset!</h1><p>WiFi, MQTT, and plug settings have been cleared.</p><a href='/'>Back</a>");
    });

    // Restart endpoint - restarts the ESP8266
    server->on("/restart", HTTP_GET, [](AsyncWebServerRequest *request){
        request->send(200, "text/html", "<h1>Restarting...</h1><p>The device will restart in a few seconds.</p>");
        delay(1000);
        ESP.restart();
    });

    // Remote action: button press from controller page (id=1..5, status=on|off)
    server->on("/remote_action", HTTP_GET, [](AsyncWebServerRequest *request){
        if (request->hasParam("id") && request->hasParam("status")) {
            int id = request->getParam("id")->value().toInt();
            String status = request->getParam("status")->value();
            if (handleAction(id, status)) {
                request->send(200, "application/json", "{\"ok\":true}");
            } else {
                request->send(400, "text/plain", "Invalid id or status");
            }
        } else {
            request->send(400, "text/plain", "Missing id or status");
        }
    });

        // Handle 404
        server->onNotFound([](AsyncWebServerRequest *request){
            Serial.print("404 - Not found: ");
            Serial.println(request->url());
            request->send(404, "text/plain", "Not found");
        });
        
        routesRegistered = true;
        Serial.println("Web server routes registered");
    }
}

void startWebServer() {
    if (server != nullptr) {
        // Check if WiFi is in STA mode (connected) or AP mode
        if (WiFi.status() == WL_CONNECTED) {
            // Station mode - connected to WiFi
            server->begin();
            Serial.print("Web server started on port ");
            Serial.println(serverPort);
            Serial.print("Access the portal at: http://");
            Serial.println(WiFi.localIP());
        } else if (WiFi.getMode() == WIFI_AP || WiFi.getMode() == WIFI_AP_STA) {
            // Access Point mode - serving configuration portal
            server->begin();
            Serial.print("Web server started on port ");
            Serial.println(serverPort);
            Serial.print("Access the configuration portal at: http://");
            Serial.println(WiFi.softAPIP());
        } else {
            Serial.println("Cannot start web server: WiFi not initialized");
        }
    } else {
        Serial.println("Cannot start web server: server not initialized");
    }
}

void stopWebServer() {
    if (server != nullptr) {
        server->end();
        Serial.println("Web server stopped");
    }
}

void startApServer() {
    // AP+STA so config portal is up and we can still try to reconnect to saved WiFi
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP("ESP8266-Config");  // Default AP credentials
    IPAddress AP_IP(192, 168, 4, 1);
    WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0));

    Serial.print("Access Point started (AP+STA). SSID: ESP8266-Config");
    Serial.print(", IP: ");
    Serial.println(AP_IP);

    // --- Initialize and start web server on AP ---
    initWebServer(80);
    startWebServer();
}