#ifndef PROCESS_QUEUE_H
#define PROCESS_QUEUE_H

#include <Arduino.h>
#include <stdint.h>

#define REMOTE_OUTLET_STATUS "esp32/5-button-remote-outlet/status"
#define REMOTE_OUTLET_ACTION "esp32/5-button-remote-outlet/action"

// PCF8575 output pin numbers (inverted: LOW = ON, HIGH = OFF)
#define OUT_0  0
#define OUT_1  1
#define OUT_2  2
#define OUT_3  3
#define OUT_8  8
#define OUT_9  9
#define OUT_10 10
#define OUT_11 11
#define OUT_12 12
#define OUT_13 13

#define PCF_OUT_ON   LOW
#define PCF_OUT_OFF  HIGH

// Hold time for outlet pulse (milliseconds)
#define HOLD_TIME_MS 3000

// Outlet mapping: each plug_id (1..5) has a pin for ON and a pin for OFF
typedef struct {
    uint8_t pin_on;
    uint8_t pin_off;
} OutletPins;

// Invalid sentinel (PCF8575 pins are 0-15)
#define OUTLET_PINS_INVALID 0xFF

// Returns OutletPins for the given plug_id (1..5). If invalid, pin_on and pin_off are OUTLET_PINS_INVALID.
OutletPins getMappingPin(unsigned int plug_id);

// Process all pending queue messages: send MQTT or perform turn on/off for plugs.
// Call from loop().
void handleQueue(void);

#endif // PROCESS_QUEUE_H
