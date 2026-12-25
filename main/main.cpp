/*
 * SPDX-FileCopyrightText: 2026 Francis Van Roie / openHASP
 *
 * SPDX-License-Identifier: MIT
 */
#include "esp_log.h"
#include "nvs_flash.h"

#include "esp_board_device.h"
#include "esp_board_manager.h"
#include "esp_board_periph.h"

#if CONFIG_ESP_BOARD_DEV_LCD_TOUCH_SUPPORT == 1
#include "esp_lcd_touch.h"
#endif

#include "esp_lcd_panel_ops.h"
#include "dev_display_lcd.h"  // for dev_display_lcd_handles_t
// or the generated / device headers that declare the structs

#include "board_lvgl.hpp"
#include "esp_lv_adapter.h"
#include "lvgl.h"

#include "hasp_fs.hpp"
#include "hasp_ftp.hpp"
#include "hasp_http.hpp"
#include "hasp_log.hpp"
#include "hasp_mqtt.hpp"
#include "hasp_service_manager.hpp"
#include "hasp_time.hpp"
#include "hasp_wifi.hpp"

#include "Hasp.hpp"
// #include "credentials.hpp"

static const char *TAG = "main";

static ServiceManager mgr;
static HaspWifi wifi;
static HaspFtp ftp(mgr);        // only knows the manager
static HaspHttp http(mgr);      // only knows the manager
static HaspMqtt mqtt(mgr);      // only knows the manager
static HaspTime time_svc(mgr);  // only knows the manager

// extern const esp_board_device_desc_t g_esp_board_devices[];

static void lvgl_log_cb(lv_log_level_t level, const char *buf)
{
    /*
    LV_LOG_LEVEL_TRACE: A lot of logs to give detailed information
    LV_LOG_LEVEL_INFO: Log important events.
    LV_LOG_LEVEL_WARN: Log if something unwanted happened but didn't cause a problem.
    LV_LOG_LEVEL_ERROR: Log only critical issues, where the system may fail.
    LV_LOG_LEVEL_USER: Log only custom log messages added by the user.
    */
    esp_log_level_t log_level = ESP_LOG_VERBOSE;

    // Routes directly through the standard formatter engine with an LVGL tag label
    switch (level) {
        case LV_LOG_LEVEL_TRACE:
            log_level = ESP_LOG_DEBUG;
            break;
        case LV_LOG_LEVEL_INFO:
            log_level = ESP_LOG_INFO;
            break;
        case LV_LOG_LEVEL_WARN:
            log_level = ESP_LOG_WARN;
            break;
        case LV_LOG_LEVEL_ERROR:
            log_level = ESP_LOG_ERROR;
            break;
        default:
            log_level = ESP_LOG_VERBOSE;
            break;
    }

    hasp_log_printf_with_tag(log_level, "LVGL", "%s\n", buf);
}

static void app_ui_init()
{
    if (esp_lv_adapter_lock(-1) == ESP_OK) {
        lv_obj_t *scr = lv_screen_active();
        lv_obj_set_style_bg_color(scr, lv_color_hex(0x00FFFF), 0);

        lv_obj_t *label = lv_label_create(scr);
        lv_label_set_text(label, "openHASP + LVGL9");
        lv_obj_center(label);

        esp_lv_adapter_unlock();
    }
}

static void board_init()
{
    esp_board_manager_print_board_info();
    ESP_ERROR_CHECK(esp_board_manager_init());
    esp_board_manager_print();

// Re-initialize the Makerfabs SD card to ensure it is mounted and ready for use
// after the LVGL display is initialized. This is a workaround for an issue where
// the SD card may not be properly initialized on some boards.
#if 0
    esp_board_manager_deinit_device_by_name("sdcard");
    esp_board_periph_deinit("spi_master");
    esp_board_periph_init("spi_master");
    esp_board_manager_init_device_by_name("sdcard");
#endif
}

extern "C" void app_main()
{
    // Run the board initialization from board manager config
    board_init();  // initialize the board and peripherals (GPIO, I2C, SPI, etc.)

    // Run the LVGL initialization from board manager custom config
    ESP_ERROR_CHECK(board_lvgl_init());

    // From here the LVGL task runs; app_main can return or do other work

    // Set the LVGL log callback
    lv_log_register_print_cb(lvgl_log_cb);
    hasp_log_init();

    ESP_ERROR_CHECK(nvs_flash_init());

    ESP_ERROR_CHECK(hasp_fs_init());  // before network services

    // Registration order = start order
    mgr.add(&wifi);
    mgr.add(&http);
    mgr.add(&mqtt);
    mgr.add(&ftp);
    mgr.add(&time_svc);

#if defined(WIFI_SSID) && defined(WIFI_PASSWORD) && defined(WIFI_HOSTNAME)
    // First-time credentials (comment out after first run)
    {
        JsonDocument doc;
        doc["wifi"]["ssid"] = WIFI_SSID;
        doc["wifi"]["password"] = WIFI_PASSWORD;
        doc["wifi"]["hostname"] = WIFI_HOSTNAME;
        mgr.set_config(doc.as<JsonObject>());
    }
#endif

#if defined(MQTT_USERNAME) && defined(MQTT_PASSWORD) && defined(MQTT_BROKER)
    {
        JsonDocument doc;
        doc["mqtt"]["host"] = MQTT_BROKER;
        doc["mqtt"]["port"] = MQTT_PORT;
        doc["mqtt"]["user"] = MQTT_USERNAME;
        doc["mqtt"]["password"] = MQTT_PASSWORD;
        doc["mqtt"]["client_id"] = MQTT_CLIENT_ID;
        mgr.set_config(doc.as<JsonObject>());
    }
#endif

    {
        JsonDocument doc;
        doc["time"]["server"] = "pool.ntp.org";
        doc["time"]["server2"] = "time.nist.gov";
        doc["time"]["tz"] = "CET-1CEST,M3.5.0,M10.5.0/3";
        doc["time"]["interval"] = 60;  // minutes
        mgr.set_config(doc.as<JsonObject>());
    }

    app_ui_init();
    hasp.init();  // initialize fonts, styles, pages

    vTaskDelay(pdMS_TO_TICKS(500));  // debug
    hasp.pages.load("settings");     // load the settings page first to avoid a blank screen

    mgr.startAll();  // wifi first, then http

    // Wait until we have an IP (simple polling for MVP)
    while (!wifi.isConnected()) {
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    ESP_LOGI(TAG, "IP: %s", wifi.getIp().c_str());

    // Wait for the first NTP answer (max ~30 s)
    for (int i = 0; i < 60 && !time_svc.isSynced(); ++i) {
        vTaskDelay(pdMS_TO_TICKS(500));
    }

    if (time_svc.isSynced()) {
        ESP_LOGI(TAG, "Time: %s (epoch %lld)", time_svc.iso8601().c_str(), static_cast<long long>(time_svc.epoch()));
    } else {
        ESP_LOGW(TAG, "NTP sync did not complete yet");
    }
}
