#include "messageQueue.h"
#include <string.h>

static QueueMessage s_queue[QUEUE_CAPACITY];
static size_t s_head = 0;  // next read index
static size_t s_tail = 0;  // next write index
static size_t s_count = 0;

void queueInit(void) {
    s_head = 0;
    s_tail = 0;
    s_count = 0;
}

bool queuePush(const QueueMessage* msg) {
    if (!msg || s_count >= QUEUE_CAPACITY) {
        return false;
    }
    s_queue[s_tail] = *msg;
    s_queue[s_tail].payload[QUEUE_PAYLOAD_MAX_LEN - 1] = '\0';
    if (msg->action != QUEUE_ACTION_SEND_MQTT) {
        s_queue[s_tail].payload[0] = '\0';
    }
    s_tail = (s_tail + 1) % QUEUE_CAPACITY;
    s_count++;
    return true;
}

bool queuePushEx(uint8_t action, uint8_t action_type, uint8_t id, const char* payload) {
    if (s_count >= QUEUE_CAPACITY) {
        return false;
    }
    QueueMessage msg = {0};
    msg.action = action;
    msg.action_type = action_type;
    msg.id = id;
    if (action == QUEUE_ACTION_SEND_MQTT && payload) {
        strncpy(msg.payload, payload, QUEUE_PAYLOAD_MAX_LEN - 1);
        msg.payload[QUEUE_PAYLOAD_MAX_LEN - 1] = '\0';
    } else {
        msg.payload[0] = '\0';
    }
    return queuePush(&msg);
}

bool queuePop(QueueMessage* msg) {
    if (!msg || s_count == 0) {
        return false;
    }
    *msg = s_queue[s_head];
    s_head = (s_head + 1) % QUEUE_CAPACITY;
    s_count--;
    return true;
}

bool queueEmpty(void) {
    return s_count == 0;
}

bool queueFull(void) {
    return s_count >= QUEUE_CAPACITY;
}

size_t queueSize(void) {
    return s_count;
}

bool handleAction(int id, const String& status) {
    if (id < 1 || id > 5 || (status != "on" && status != "off")) {
        return false;
    }
    Serial.print("remote_action: button ");
    Serial.print(id);
    Serial.print(" ");
    Serial.println(status);

    String payloadMsg = "button " + String(id) + " " + status;
    if (queuePushEx(QUEUE_ACTION_SEND_MQTT, QUEUE_ACTION_TYPE_SEND_MESSAGE, (uint8_t)id, payloadMsg.c_str())) {
        // Queued
    } else {
        Serial.println("remote_action: queue full (send MQTT)");
    }

    uint8_t actionType = (status == "on") ? QUEUE_ACTION_TYPE_TURN_ON : QUEUE_ACTION_TYPE_TURN_OFF;
    if (queuePushEx(QUEUE_ACTION_PERFORM, actionType, (uint8_t)id, nullptr)) {
        // Queued
    } else {
        Serial.println("remote_action: queue full (perform)");
    }

    return true;
}
