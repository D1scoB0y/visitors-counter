/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

#include "ip4_addr.h"
#include "stm32h745xx.h"
#include "cJSON.h"
#include "lwip.h"
#include "lwip/api.h"
#include "event_groups.h"
#include <mqtt/client.h>
#include <string.h>

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

#define BIT_0 (1 << 0)

#define TCP_PORT 5000
#define HTTP_PORT 80

#define MQTT_BROKER_ADDR "192.168.10.10"
#define MQTT_BROKER_PORT 1883

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */

extern struct netif gnetif;
extern EventGroupHandle_t dhcpEventGroup;

/* USER CODE END Variables */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

void StartDefaultTask(void *_)
{
    MX_LWIP_Init();

    printf("Wait DHCP...\r\n");

    while (!dhcp_supplied_address(&gnetif)) { osDelay(500); };
    printf("IP: %s\r\n", ip4addr_ntoa(&gnetif.ip_addr));

    xEventGroupSetBits(dhcpEventGroup, BIT_0);

    vTaskDelete(NULL);
}

void StartTcpTask(void *_)
{
    xEventGroupWaitBits(dhcpEventGroup, BIT_0, pdFALSE, pdTRUE, portMAX_DELAY);

    printf("Starting TCP server...\r\n");

    struct netconn *server = netconn_new(NETCONN_TCP);
    netconn_bind(server, IP_ADDR_ANY, TCP_PORT);
    netconn_listen(server);

    struct netconn *client;

    printf("TCP server ready (:%d)\r\n", TCP_PORT);

    for (;;) {
        if (netconn_accept(server, &client) == ERR_OK) {
            struct netbuf *buf;

            if (netconn_recv(client, &buf) == ERR_OK) {
                void *data;
                u16_t len;

                do {
                    netbuf_data(buf, &data, &len);
                    netconn_write(client, data, len, NETCONN_COPY);
                } while (netbuf_next(buf) >= 0);

                netbuf_delete(buf);
            }

            netconn_close(client);
            netconn_delete(client);
        }
    }
}

typedef struct {
    int enabled;
    int toggle_delay;
} led_state_t;

static led_state_t leds_state[3];

static void led_task(int led_index, GPIO_TypeDef *led_port, int led_pin)
{
    for (;;) {
        if (leds_state[led_index].enabled) {
            HAL_GPIO_TogglePin(led_port, led_pin);
        } else {
            HAL_GPIO_WritePin(led_port, led_pin, GPIO_PIN_RESET);
        }

        int delay = leds_state[led_index].toggle_delay >= 100 ? leds_state[led_index].toggle_delay : 100;
        osDelay(delay);
    }
}

void StartLed1Task(void *_)
{
    led_task(0, LED1_GPIO_Port, LED1_Pin);
}

void StartLed2Task(void *_)
{
    led_task(1, LED2_GPIO_Port, LED2_Pin);
}

void StartLed3Task(void *_)
{
    led_task(2, LED3_GPIO_Port, LED3_Pin);
}

void leds_handler(u8_t *payload, u32_t tot_len)
{
    cJSON *json = cJSON_ParseWithLength((const char *)payload, tot_len);
    if (!json) {
        printf("MQTT invalid json\r\n");
        return;
    }

    char *string = cJSON_PrintUnformatted(json);

    printf("MQTT got json: %s\r\n", string);

    cJSON_free(string);

    const cJSON *led_index_obj = cJSON_GetObjectItemCaseSensitive(json, "ledIndex");
    if (!cJSON_IsNumber(led_index_obj)) {
        printf("MQTT invalid ledIndex field value\r\n");
        goto cleanup;
    }

    const cJSON *enabled_obj = cJSON_GetObjectItemCaseSensitive(json, "enabled");
    if (!cJSON_IsBool(enabled_obj)) {
        printf("MQTT invalid enabled field value\r\n");
        goto cleanup;
    }

    const cJSON *toggle_delay_obj = cJSON_GetObjectItemCaseSensitive(json, "toggleDelay");
    if (!cJSON_IsNumber(toggle_delay_obj)) {
        printf("MQTT invalid toggleDelay field value\r\n");
        goto cleanup;
    }

    int led_index = led_index_obj->valueint;
    leds_state[led_index].enabled = cJSON_IsTrue(enabled_obj);
    leds_state[led_index].toggle_delay = toggle_delay_obj->valueint;

cleanup:
    cJSON_Delete(json);
}

void StartMqttInitTask(void *_)
{
    xEventGroupWaitBits(dhcpEventGroup, BIT_0, pdFALSE, pdTRUE, portMAX_DELAY);

    ip4_addr_t addr;
    ip4addr_aton(MQTT_BROKER_ADDR, &addr);

    mqtt_connect_args_t args = {
        .addr = addr,
        .port = MQTT_BROKER_PORT,
    };

    mqtt_add_sub("mcu/config/leds", leds_handler);
    mqtt_connect(&args);

    vTaskDelete(NULL);
}

/* USER CODE END Application */
