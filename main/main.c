/*
 * Transmisor CSI (ESP32-C5): SoftAP que responde a los pings del receptor.
 * Cada respuesta ICMP la genera lwIP automáticamente y es la trama de la que
 * el receptor extrae el CSI. Basado en esp-idf examples/wifi/getting_started/softAP
 * y en la arquitectura emisor/receptor de espressif/esp-csi.
 */

#include <string.h>
#include <inttypes.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_event.h"
#include "esp_wifi.h"
#include "esp_netif.h"

static const char *TAG = "csi_tx";

static void wifi_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_AP_STACONNECTED) {
        wifi_event_ap_staconnected_t *ev = data;
        ESP_LOGI(TAG, "Receptor conectado " MACSTR " (aid %d)", MAC2STR(ev->mac), ev->aid);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_AP_STADISCONNECTED) {
        wifi_event_ap_stadisconnected_t *ev = data;
        ESP_LOGW(TAG, "Receptor desconectado " MACSTR " (reason %d)", MAC2STR(ev->mac), ev->reason);
    } else if (base == IP_EVENT && id == IP_EVENT_ASSIGNED_IP_TO_CLIENT) {
        ip_event_assigned_ip_to_client_t *ev = data;
        ESP_LOGI(TAG, "IP " IPSTR " asignada a " MACSTR, IP2STR(&ev->ip), MAC2STR(ev->mac));
    }
}

static void wifi_init_softap(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_ASSIGNED_IP_TO_CLIENT, wifi_event_handler, NULL));

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_start());

    /* Sin país explícito ("01") el driver rechaza el canal 149 en modo AP */
    ESP_ERROR_CHECK(esp_wifi_set_country_code(CONFIG_TX_COUNTRY, false));

#if CONFIG_TX_BAND_5G
    ESP_ERROR_CHECK(esp_wifi_set_band_mode(WIFI_BAND_MODE_5G_ONLY));
#else
    ESP_ERROR_CHECK(esp_wifi_set_band_mode(WIFI_BAND_MODE_2G_ONLY));
#endif

    /* Sin 11ac/11ax: las respuestas salen en HT20, igual que en las pruebas con router */
    wifi_protocols_t protocols = {
        .ghz_2g = WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G | WIFI_PROTOCOL_11N,
        .ghz_5g = WIFI_PROTOCOL_11A | WIFI_PROTOCOL_11N,
    };
    ESP_ERROR_CHECK(esp_wifi_set_protocols(WIFI_IF_AP, &protocols));
    wifi_bandwidths_t bw = { .ghz_2g = WIFI_BW20, .ghz_5g = WIFI_BW20 };
    ESP_ERROR_CHECK(esp_wifi_set_bandwidths(WIFI_IF_AP, &bw));

    wifi_config_t ap_config = {
        .ap = {
            .ssid = CONFIG_TX_WIFI_SSID,
            .ssid_len = strlen(CONFIG_TX_WIFI_SSID),
            .password = CONFIG_TX_WIFI_PASSWORD,
            .channel = CONFIG_TX_CHANNEL,
            .max_connection = CONFIG_TX_MAX_STA,
            .authmode = WIFI_AUTH_WPA2_PSK,
            .pmf_cfg = { .required = false },
        },
    };
    if (strlen(CONFIG_TX_WIFI_PASSWORD) == 0) {
        ap_config.ap.authmode = WIFI_AUTH_OPEN;
    }
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_config));
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));

    uint8_t mac[6];
    uint8_t primary;
    wifi_second_chan_t second;
    ESP_ERROR_CHECK(esp_wifi_get_mac(WIFI_IF_AP, mac));
    ESP_ERROR_CHECK(esp_wifi_get_channel(&primary, &second));
    ESP_LOGI(TAG, "SoftAP \"%s\" activo | BSSID " MACSTR " | canal %u | IP 192.168.4.1",
             CONFIG_TX_WIFI_SSID, MAC2STR(mac), primary);
    if (primary != CONFIG_TX_CHANNEL) {
        ESP_LOGW(TAG, "Canal pedido %d, canal real %u", CONFIG_TX_CHANNEL, primary);
    }
}

static void status_task(void *arg)
{
    wifi_sta_list_t list;
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(CONFIG_TX_STATUS_PERIOD_S * 1000));
        if (esp_wifi_ap_get_sta_list(&list) != ESP_OK || list.num == 0) {
            ESP_LOGI(TAG, "Esperando receptor...");
            continue;
        }
        for (int i = 0; i < list.num; i++) {
            ESP_LOGI(TAG, "Receptor " MACSTR " RSSI %d dBm", MAC2STR(list.sta[i].mac), list.sta[i].rssi);
        }
    }
}

void app_main(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    wifi_init_softap();
    xTaskCreate(status_task, "status", 3072, NULL, 3, NULL);
}
