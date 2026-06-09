#ifndef MESSAGE_QUEUE_H
#define MESSAGE_QUEUE_H

#include <Arduino.h>
#include <stdint.h>
#include <stdbool.h>

// Action: 1 = send MQTT, 2 = perform action
#define QUEUE_ACTION_SEND_MQTT    1
#define QUEUE_ACTION_PERFORM      2

// Action type: 1 = send message, 2 = turn on, 3 = turn off
#define QUEUE_ACTION_TYPE_SEND_MESSAGE  1
#define QUEUE_ACTION_TYPE_TURN_ON       2
#define QUEUE_ACTION_TYPE_TURN_OFF      3

#define QUEUE_PAYLOAD_MAX_LEN  128
#define QUEUE_CAPACITY         16

typedef struct QueueMessage {
    uint8_t action;       // QUEUE_ACTION_SEND_MQTT or QUEUE_ACTION_PERFORM
    uint8_t action_type;  // QUEUE_ACTION_TYPE_*
    uint8_t id;           // id of the plug (1-5)
    char    payload[QUEUE_PAYLOAD_MAX_LEN];  // used only when action == QUEUE_ACTION_SEND_MQTT
} QueueMessage;

// Initialize the queue (call once from setup if needed).
void queueInit(void);

// Push a message. Returns true on success, false if queue is full.
bool queuePush(const QueueMessage* msg);

// Push with explicit fields. payload can be NULL when action != SEND_MQTT.
bool queuePushEx(uint8_t action, uint8_t action_type, uint8_t id, const char* payload);

// Pop next message into msg. Returns true if a message was available, false if empty.
bool queuePop(QueueMessage* msg);

// Return true if queue is empty.
bool queueEmpty(void);

// Return true if queue is full.
bool queueFull(void);

// Number of messages currently in the queue.
size_t queueSize(void);

// Handle remote action: validate id (1-5) and status ("on"/"off"), queue MQTT and perform messages.
// Returns true if id and status were valid (caller may send 200), false otherwise.
bool handleAction(int id, const String& status);

#endif // MESSAGE_QUEUE_H
