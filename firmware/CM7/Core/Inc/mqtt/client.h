#ifndef MQTT
#define MQTT

#include "ip4_addr.h"
#include "lwip/arch.h"

typedef void (*mqtt_topic_handler_t)(u8_t *payload, u32_t tot_len);

typedef struct {
    char topic[128];
    mqtt_topic_handler_t handler;
} mqtt_sub_t;

typedef struct {
    ip4_addr_t addr;
    u16_t port;
} mqtt_connect_args_t;

void mqtt_add_sub(const char *topic, mqtt_topic_handler_t handler);
void mqtt_connect(mqtt_connect_args_t *args);

#endif
