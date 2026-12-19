// ESP32 + ESP-IDF: connect to GMQ over mutual TLS with MQTT 5, subscribe to
// demo/#, and publish a reading every 10 seconds.
//
// The device certificate and key come from main/certs/ (see README.md); the
// broker's server certificate is checked against ESP-IDF's CA bundle.

#include <stdio.h>
#include <stdlib.h>

#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mqtt_client.h"
#include "nvs_flash.h"
#include "protocol_examples_common.h"

static const char *TAG = "gmq";

extern const char device_pem_start[] asm("_binary_device_pem_start");
extern const char device_key_start[] asm("_binary_device_key_start");

static volatile bool connected;

static void on_mqtt_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    esp_mqtt_event_handle_t event = data;
    switch ((esp_mqtt_event_id_t)id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "connected");
        connected = true;
        esp_mqtt_client_subscribe(event->client, "demo/#", 1);
        break;
    case MQTT_EVENT_DISCONNECTED:
        // Reason 0x8E: another connection is using the same certificate.
        ESP_LOGW(TAG, "disconnected");
        connected = false;
        break;
    case MQTT_EVENT_DATA:
        ESP_LOGI(TAG, "received %.*s %.*s", event->topic_len, event->topic,
                 event->data_len, event->data);
        break;
    case MQTT_EVENT_ERROR:
        if (event->error_handle->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED) {
            // 0x87 not authorized: certificate not issued by your account, or revoked.
            ESP_LOGE(TAG, "connection refused, reason 0x%02x",
                     event->error_handle->connect_return_code);
        } else {
            ESP_LOGE(TAG, "error type %d, TLS error 0x%x", event->error_handle->error_type,
                     event->error_handle->esp_tls_last_esp_err);
        }
        break;
    default:
        break;
    }
}

void app_main(void)
{
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    ESP_ERROR_CHECK(example_connect()); // Wi-Fi or Ethernet, set in menuconfig

    const esp_mqtt_client_config_t cfg = {
        .broker.address.uri = CONFIG_GMQ_BROKER_URI,
        .broker.verification.crt_bundle_attach = esp_crt_bundle_attach,
        .credentials.client_id = CONFIG_GMQ_CLIENT_ID,
        .credentials.authentication.certificate = device_pem_start,
        .credentials.authentication.key = device_key_start,
        .session.protocol_ver = MQTT_PROTOCOL_V_5, // GMQ speaks MQTT 5 only
    };
    esp_mqtt_client_handle_t client = esp_mqtt_client_init(&cfg);
    esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, on_mqtt_event, NULL);
    ESP_ERROR_CHECK(esp_mqtt_client_start(client));

    char topic[96], payload[64];
    snprintf(topic, sizeof topic, "demo/%s/temperature", CONFIG_GMQ_CLIENT_ID);
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(10000)); // well under the free plan's 20 msg/s
        if (!connected) {
            continue;
        }
        float celsius = 19.0f + (float)(esp_random() % 40) / 10.0f;
        snprintf(payload, sizeof payload, "{\"celsius\":%.1f}", celsius);
        esp_mqtt_client_publish(client, topic, payload, 0, 1, 0);
    }
}
