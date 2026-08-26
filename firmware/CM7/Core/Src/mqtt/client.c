#include "lwip/apps/mqtt.h"
#include <string.h>
#include <stdio.h>
#include <mqtt/client.h>

#define RX_BUFFER_SIZE 512
#define MAX_SUBS 8

static char rx_topic[128];
static uint8_t rx_buffer[RX_BUFFER_SIZE];
static uint32_t rx_received_len = 0;

static mqtt_sub_t subs[MAX_SUBS];
static int subs_count = 0;
static mqtt_topic_handler_t current_handler = NULL;

static mqtt_connect_args_t connect_args;
static mqtt_client_t *client;

void mqtt_add_sub(const char *topic, mqtt_topic_handler_t handler)
{
    if (subs_count >= MAX_SUBS) {
        printf("MQTT max subs reached\r\n");
        return;
    }

    strncpy(subs[subs_count].topic, topic, sizeof(subs[subs_count].topic));
    subs[subs_count].handler = handler;
    subs_count++;
}

static void incoming_publish_cb(void *_, const char *topic, u32_t tot_len)
{
    current_handler = NULL;
    rx_received_len = 0;

    if (tot_len > RX_BUFFER_SIZE) {
        printf("MQTT message too large!\r\n");
        return;
    }

    strncpy(rx_topic, topic, sizeof(rx_topic) - 1);
    rx_topic[sizeof(rx_topic) - 1] = '\0';

    for (int i = 0; i < subs_count; ++i) {
        if (strcmp(rx_topic, subs[i].topic) == 0) {
            current_handler = subs[i].handler;
            break;
        }
    }
}

static void incoming_data_cb(void *_, const u8_t *data, u16_t len, u8_t flags)
{
    if (!current_handler) {
        printf("MQTT topic handler was not set\r\n");
        return;
    }

    if (rx_received_len + len > RX_BUFFER_SIZE) {
        printf("MQTT RX buffer overflow!\r\n");
        rx_received_len = 0;
        return;
    }

    memcpy(&rx_buffer[rx_received_len], data, len);
    rx_received_len += len;

    if (flags & MQTT_DATA_FLAG_LAST) {
        if (rx_received_len < RX_BUFFER_SIZE) {
            rx_buffer[rx_received_len] = '\0';
        }

        current_handler(rx_buffer, rx_received_len);
    }
}

static void connection_cb(mqtt_client_t *client, void *_, mqtt_connection_status_t status)
{
    if (status == MQTT_CONNECT_ACCEPTED) {
        for (int i = 0; i < subs_count; ++i) {
            err_t err = mqtt_subscribe(
                client,
                subs[i].topic,
                1,
                NULL,
                NULL
            );
            if (err != ERR_OK) {
                printf("MQTT error while subscribing to %s: %d\r\n", subs[i].topic, err);
            }
        }
    } else {
        printf("MQTT connection failed: %d\r\n", status);
    }
}

void mqtt_connect(mqtt_connect_args_t *args)
{
    connect_args.addr = args->addr;
    connect_args.port = args->port;

    client = mqtt_client_new();

    mqtt_set_inpub_callback(client, incoming_publish_cb, incoming_data_cb, NULL);

    struct mqtt_connect_client_info_t client_info = {0};
    client_info.client_id = "mcu";
    client_info.keep_alive = 10;

    err_t err = mqtt_client_connect(
        client,
        &args->addr,
        args->port,
        connection_cb,
        NULL,
        &client_info
    );
    if (err != ERR_OK) {
        printf("MQTT connection error: %d\r\n", err);
    }
}
