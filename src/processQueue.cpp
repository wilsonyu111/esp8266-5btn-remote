#include "processQueue.h"
#include "messageQueue.h"
#include "mqtt_HA.h"
#include <Preferences.h>
#include <PCF8575.h>
#include <ESP8266WiFi.h>
#include <Arduino.h>

#define PLUG_ID_MIN 1
#define PLUG_ID_MAX 5
#define DEFAULT_PLUG_PIN 12

extern PCF8575 pcf8575;

const OutletPins outletPins[] = {
    { OUT_9,  OUT_8  },  // plug_id 1
    { OUT_12,  OUT_10  },  // plug_id 2
    { OUT_13,  OUT_11  },  // plug_id 3
    { OUT_3, OUT_2 },  // plug_id 4
    { OUT_1, OUT_0 },  // plug_id 5
};
#define NUM_OUTLETS (sizeof(outletPins) / sizeof(outletPins[0]))

extern Preferences preferences;

OutletPins getMappingPin(unsigned int plug_id) {
    OutletPins invalid = { OUTLET_PINS_INVALID, OUTLET_PINS_INVALID };
    if (plug_id < 1 || plug_id > NUM_OUTLETS) {
        return invalid;
    }
    return outletPins[plug_id - 1];
}

static int getPlugPin(uint8_t plugId) {
    if (plugId < PLUG_ID_MIN || plugId > PLUG_ID_MAX) {
        return -1;
    }
    String keyPin = "plug" + String(plugId) + "_pin";
    preferences.begin("settings", true);
    int pin = preferences.getInt(keyPin.c_str(), DEFAULT_PLUG_PIN);
    preferences.end();
    return pin;
}

void handleQueue(void) {
    QueueMessage msg;

    while (!queueEmpty()) {
        if (!queuePop(&msg)) {
            break;
        }

        if (msg.action == QUEUE_ACTION_SEND_MQTT) {
            if (msg.action_type == QUEUE_ACTION_TYPE_SEND_MESSAGE && msg.payload[0] != '\0') {
                if (WiFi.status() == WL_CONNECTED) {

                    if (mqttPublish(msg.payload, REMOTE_OUTLET_STATUS)) {
                        Serial.print("MQTT message sent: ");
                        Serial.println(msg.payload);
                    } else {
                        Serial.println("Failed to send MQTT message");
                    }
                }
            }
        } else if (msg.action == QUEUE_ACTION_PERFORM) {
            OutletPins o = getMappingPin(msg.id);
            if (o.pin_on != OUTLET_PINS_INVALID && o.pin_off != OUTLET_PINS_INVALID) {
                uint8_t pin = (msg.action_type == QUEUE_ACTION_TYPE_TURN_ON) ? o.pin_on : o.pin_off;
                pcf8575.write(pin, PCF_OUT_ON);
                delay(3000);
                pcf8575.write(pin, PCF_OUT_OFF);
            }
        }
    }
}
