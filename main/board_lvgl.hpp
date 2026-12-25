/*
 * SPDX-FileCopyrightText: 2026 Francis Van Roie / openHASP
 * SPDX-FileCopyrightText: 2024-2025 Espressif Systems (Shanghai) CO., LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * This file is based on or incorporates material from the Espressif Systems
 * esp-board-manager example (main.c), licensed under the Apache License 2.0.
 *
 * Changes made:
 * - Refactored into a custom BMGR device abstraction layer (board_lvgl).
 * - Added YAML policy structures for resolution and rotation mapping.
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include "esp_err.h"
#include "esp_lv_adapter.h"
#include "lvgl.h"

#include "dev_display_lcd.h"
#if CONFIG_ESP_BOARD_DEV_LCD_TOUCH_SUPPORT == 1
#include "dev_lcd_touch.h"
#endif
// #include "dev_ledc_ctrl.h"
#include "gen_board_device_custom.h"

typedef struct {
    void *brightness_handle;
    const char *brightness_device;
    const char *power_device;

    uint8_t brightness;
    bool power;

    bool has_brightness;
    bool has_power;
} board_lvgl_backlight_t;

typedef struct
{
    /* Immutable board policy for this LVGL display. */
    const dev_custom_lvgl_displays_t *lvgl_cfg;

    /* BMGR-resolved device objects. */
    dev_display_lcd_handles_t *lcd_handles;
    dev_display_lcd_config_t *lcd_cfg;
    #if CONFIG_ESP_BOARD_DEV_LCD_TOUCH_SUPPORT == 1
    dev_lcd_touch_handles_t *touch_handles; // Pointer to the touch handles for this display, if any.
    #endif
    
    /* Optional backlight BMGR object. */
    // void *backlight;
    board_lvgl_backlight_t backlight;

    /* LVGL object created from the above. */
    lv_display_t *lv_display;

} board_lvgl_display_t;

esp_err_t board_lvgl_init(void);

#ifdef __cplusplus
}
#endif