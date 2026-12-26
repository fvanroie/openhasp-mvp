/**
 * Пример: WiFi STA + SPIFFS + FTP-сервер.
 *
 * 1) Подставь WIFI_SSID / WIFI_PASSWORD.
 * 2) Собери и прошей.
 * 3) В логе смотри IP платы.
 * 4) FileZilla: хост=IP, порт 21, user/password, Passive mode.
 *
 * SPIFFS монтируется в /spiffs — это корень FTP ("/").
 */

#include <stdio.h>
#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_spiffs.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "simple_ftp_server.h"

static const char *TAG = "ftp_ex";

#define WIFI_SSID      "YOUR_SSID"
#define WIFI_PASSWORD  "YOUR_PASSWORD"

#define FTP_USER       "user"
#define FTP_PASS       "password"
#define FTP_BASE_PATH  "/spiffs"

#define WIFI_CONNECTED_BIT BIT0
static EventGroupHandle_t s_wifi_events;

static void on_ftp_event(simple_ftp_event_t evt, uint32_t free_b, uint32_t total_b, void *ctx)
{
    (void)ctx;
    switch (evt) {
    case SIMPLE_FTP_EVT_CONNECT:
        ESP_LOGI(TAG, "FTP: клиент подключился");
        break;
    case SIMPLE_FTP_EVT_DISCONNECT:
        ESP_LOGI(TAG, "FTP: клиент отключился");
        break;
    case SIMPLE_FTP_EVT_FREE_SPACE_CHANGE:
        ESP_LOGI(TAG, "FTP: место %lu / %lu", (unsigned long)free_b, (unsigned long)total_b);
        break;
    }
}

static void on_ftp_xfer(simple_ftp_xfer_event_t evt, const char *name, uint32_t n, void *ctx)
{
    (void)ctx;
    switch (evt) {
    case SIMPLE_FTP_XFER_UPLOAD_START:
        ESP_LOGI(TAG, "upload start: %s", name);
        break;
    case SIMPLE_FTP_XFER_DOWNLOAD_START:
        ESP_LOGI(TAG, "download start: %s (%lu)", name, (unsigned long)n);
        break;
    case SIMPLE_FTP_XFER_STOP:
        ESP_LOGI(TAG, "transfer done: %s (%lu bytes)", name, (unsigned long)n);
        break;
    case SIMPLE_FTP_XFER_ERROR:
        ESP_LOGW(TAG, "transfer error: %s", name);
        break;
    default:
        break;
    }
}

static void wifi_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGW(TAG, "WiFi disconnected, retry...");
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *e = data;
        ESP_LOGI(TAG, "got IP: " IPSTR, IP2STR(&e->ip_info.ip));
        xEventGroupSetBits(s_wifi_events, WIFI_CONNECTED_BIT);
    }
}

static void wifi_init_sta(void)
{
    s_wifi_events = xEventGroupCreate();
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL));

    wifi_config_t wcfg = {0};
    strncpy((char *)wcfg.sta.ssid, WIFI_SSID, sizeof(wcfg.sta.ssid));
    strncpy((char *)wcfg.sta.password, WIFI_PASSWORD, sizeof(wcfg.sta.password));
    wcfg.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wcfg));
    ESP_ERROR_CHECK(esp_wifi_start());

    EventBits_t bits = xEventGroupWaitBits(s_wifi_events, WIFI_CONNECTED_BIT,
                                           pdFALSE, pdTRUE, pdMS_TO_TICKS(20000));
    if (!(bits & WIFI_CONNECTED_BIT)) {
        ESP_LOGE(TAG, "WiFi timeout — FTP снаружи не откроется");
    }
}

static void mount_spiffs(void)
{
    esp_vfs_spiffs_conf_t conf = {
        .base_path = FTP_BASE_PATH,
        .partition_label = NULL,
        .max_files = 8,
        .format_if_mount_failed = true,
    };
    esp_err_t err = esp_vfs_spiffs_register(&conf);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "SPIFFS mount failed: %s", esp_err_to_name(err));
        ESP_LOGE(TAG, "Нужна partition table со SPIFFS (или поменяй пример на LittleFS/SD)");
        abort();
    }
    size_t total = 0, used = 0;
    esp_spiffs_info(NULL, &total, &used);
    ESP_LOGI(TAG, "SPIFFS: used %u / %u", (unsigned)used, (unsigned)total);

    /* тестовый файл, чтобы в FileZilla сразу что-то было видно */
    FILE *f = fopen(FTP_BASE_PATH "/hello.txt", "w");
    if (f) {
        fputs("Hello from ESP-IDF FTP\n", f);
        fclose(f);
    }
}

void app_main(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    }

    wifi_init_sta();
    mount_spiffs();

    simple_ftp_config_t cfg = SIMPLE_FTP_CONFIG_DEFAULT();
    cfg.user = FTP_USER;
    cfg.pass = FTP_PASS;
    cfg.base_path = FTP_BASE_PATH;
    cfg.event_cb = on_ftp_event;
    cfg.xfer_cb = on_ftp_xfer;

    simple_ftp_handle_t ftp;
    ESP_ERROR_CHECK(simple_ftp_create(&cfg, &ftp));
    ESP_ERROR_CHECK(simple_ftp_start(ftp));
    ESP_LOGI(TAG, "FTP ready: user=%s pass=%s base=%s", FTP_USER, FTP_PASS, FTP_BASE_PATH);

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}
