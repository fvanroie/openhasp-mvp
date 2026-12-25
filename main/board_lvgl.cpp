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

#include "board_lvgl.hpp"

#include "sdkconfig.h"
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "esp_err.h"
#include "esp_log.h"

#include "esp_board_manager.h"

static const char *TAG = "board_lvgl";

#define BOARD_LVGL_ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))

/*
 * Convert the board YAML's integer rotation into the adapter enum.
 *
 * Keep this mapping here rather than putting esp_lv_adapter types into
 * the BMGR-generated configuration structure.
 */
static esp_lv_adapter_rotation_t board_lvgl_rotation_from_degrees(int16_t degrees)
{
    switch (degrees) {
        case 0:
            return ESP_LV_ADAPTER_ROTATE_0;

        case 90:
            return ESP_LV_ADAPTER_ROTATE_90;

        case 180:
            return ESP_LV_ADAPTER_ROTATE_180;

        case 270:
            return ESP_LV_ADAPTER_ROTATE_270;

        default:
            ESP_LOGE(TAG, "Unsupported LVGL rotation: %d", degrees);
            return ESP_LV_ADAPTER_ROTATE_0;
    }
}

#if CONFIG_ESP_BOARD_DEV_LCD_TOUCH_SUPPORT == 1
#include "esp_lcd_touch.h"
#endif

#include "esp_lv_adapter.h"  // Voor esp_lv_adapter_rotation_t

static esp_err_t board_lvgl_get_device_handle(const char *name, void **handle)
{
    if (!name || !name[0] || !handle) {
        return ESP_ERR_INVALID_ARG;
    }

    *handle = nullptr;
    return esp_board_manager_get_device_handle(name, handle);
}

#if CONFIG_ESP_BOARD_DEV_LCD_TOUCH_SUPPORT == 1
static void apply_touch_rotation(esp_lcd_touch_handle_t tp, esp_lv_adapter_rotation_t rot)
{
    auto &flags = tp->config.flags;

    // Store the current starting values from config when ROTATE_0 for display
    bool sw = flags.swap_xy;
    bool mx = flags.mirror_x;
    bool my = flags.mirror_y;

    // Calculate new flags depending on the new rotation
    switch (rot) {
        case ESP_LV_ADAPTER_ROTATE_0:
            return;

        case ESP_LV_ADAPTER_ROTATE_90:
            flags.swap_xy = !sw;
            flags.mirror_x = my ^ !sw;
            flags.mirror_y = mx ^ sw;
            break;

        case ESP_LV_ADAPTER_ROTATE_180:
            flags.swap_xy = sw;
            flags.mirror_x = !mx;
            flags.mirror_y = !my;
            break;

        case ESP_LV_ADAPTER_ROTATE_270:
            flags.swap_xy = !sw;
            flags.mirror_x = my ^ sw;
            flags.mirror_y = mx ^ !sw;
            break;
    }
}
#endif

#if CONFIG_ESP_BOARD_DEV_LCD_TOUCH_SUPPORT == 1
static esp_err_t board_lvgl_attach_touch(board_lvgl_display_t *d)
{
    const char *touch_name = static_cast<const char *>(d->lvgl_cfg->touch);
    if (!touch_name || !touch_name[0]) {
        return ESP_OK;  // No touch device configured for this display, so nothing to attach.
    }

    // Resolve the touch device handle from BMGR
    dev_lcd_touch_handles_t *touch_handles = nullptr;
    esp_err_t ret = board_lvgl_get_device_handle(touch_name, (void **)&touch_handles);
    if (ret != ESP_OK) {
        return ret;
    }

    if (!touch_handles || !touch_handles->touch_handle) {
        ESP_LOGE(TAG, "Touch device '%s' has no touch handle", d->lvgl_cfg->touch);
        return ESP_ERR_INVALID_STATE;
    }

    apply_touch_rotation(touch_handles->touch_handle, ESP_LV_ADAPTER_ROTATE_0);
    esp_lv_adapter_touch_config_t cfg = ESP_LV_ADAPTER_TOUCH_DEFAULT_CONFIG(d->lv_display, touch_handles->touch_handle);

    cfg.callbacks = (typeof(cfg.callbacks)){ 0 };

    lv_indev_t *indev = esp_lv_adapter_register_touch(&cfg);
    if (!indev) {
        ESP_LOGE(TAG, "Failed to attach touch '%s' to display '%s'", d->lvgl_cfg->touch, d->lvgl_cfg->lcd);
        return ESP_FAIL;
    }

    LV_IMG_DECLARE(mouse_cursor_icon); /*Declare the image file.*/
    lv_obj_t *cursor = lv_image_create(lv_display_get_layer_sys(d->lv_display));
    lv_image_set_src(cursor, &mouse_cursor_icon);
    lv_indev_set_cursor(indev, cursor);

    return ESP_OK;
}
#endif

static esp_err_t board_lvgl_attach_backlight(board_lvgl_display_t *d)
{
    auto &bl = d->backlight;

    bl.brightness = 50;
    bl.power = true;

    const char *brightness = static_cast<const char *>(d->lvgl_cfg->backlight);
    const char *power = static_cast<const char *>(d->lvgl_cfg->backlight_power);

    if (brightness && brightness[0]) {
        esp_err_t ret = esp_board_manager_get_device_handle(brightness, &bl.brightness_handle);

        if (ret != ESP_OK) {
            return ret;
        }

        bl.brightness_device = brightness;
        bl.has_brightness = true;
    }

    if (power && power[0]) {
        bl.power_device = power;
        bl.has_power = true;
    }

    // Apply initial hardware state.
    // Implementation depends on the underlying device APIs.

    return ESP_OK;
}

/*

 *
 * The LVGL policy supplies the buffer/rotation settings that are specific
 * to this LVGL display instance.
 */
/**
 * @brief Register one BMGR LCD device with esp_lv_adapter using a deterministic
 *        internal-SRAM draw buffer policy.
 *
 * Design choices & memory model:
 *
 * This is intentionally very close to Espressif's BMGR LVGL example:
 *
 *   display_lcd config
 *       |
 *       +-- SPI / I80 / PARLIO
 *       +-- RGB
 *       +-- RGB 3-wire SPI
 *       +-- DSI
 *
 * 1. Fixed Internal-SRAM Budget (CONFIG_OPENHASP_LVGL_BUFFER_SIZE):
 *    - LVGL draw buffers are always allocated in fast internal DMA SRAM
 *      (use_psram = false) rather than PSRAM. Partial-stripe rendering performs
 *      heavy random-access blending/font rasterization where internal SRAM avoids
 *      SPI/OSPI cache-miss latency and eliminates extra DMA bounce-buffer copies.
 *    - Total draw buffer memory per display is bounded at compile time by
 *      CONFIG_OPENHASP_LVGL_BUFFER_SIZE (typically 32 KB on S3/P4, 16 KB on
 *      SRAM-constrained targets such as C3/C6/S2, floored at 16 KB).
 *
 * 2. Orientation-Invariant Buffer Height:
 *    - esp_lv_adapter sizes its draw buffer from the logical (post-rotation)
 *      horizontal resolution: `logical_width * buffer_height * bytes_per_pixel`.
 *    - When rotation is 90° or 270°, physical width and height are swapped before
 *      dividing total_buffer_size so the allocated RAM footprint stays identical
 *      across all four orientations (0°, 90°, 180°, 270°).
 *
 * 3. Bus-Aware Double Buffering:
 *    - Standard 1-bit SPI (`data_width <= 1`): Enables `require_double_buffer` and
 *      halves `buffer_height` per buffer (`2 x (total_buffer_size / 2)`). This
 *      overlaps CPU stripe rendering with slower SPI DMA transfers while keeping
 *      total SRAM consumption strictly within `total_buffer_size`.
 *    - Quad/Octal SPI (`data_width > 1`), I80, and PARLIO: Uses a single full-size
 *      buffer (`require_double_buffer = false`). Parallel and multi-line buses
 *      transfer stripes fast enough that a single larger buffer reduces per-stripe
 *      LVGL overhead more effectively than DMA pipelining.
 *    - RGB, RGB 3-wire SPI, and MIPI DSI: Uses `DOUBLE_PARTIAL` / `TRIPLE_PARTIAL`
 *      tearing avoidance with a single internal-SRAM draw buffer. Full-screen
 *      framebuffers live in PSRAM (owned by the `esp_lcd` panel driver), and
 *      rendered stripes are copied/rotated directly into the PSRAM framebuffers
 *      without allocating a separate rotation scratch buffer.
 *
 * 4. Hardware 2D Acceleration (PPA):
 *    - Automatically enables `enable_ppa_accel` on SoCs with Pixel-Processing
 *      Accelerator hardware (`CONFIG_SOC_PPA_SUPPORTED`, e.g. ESP32-P4) to offload
 *      display rotation and blitting from the CPU.
 *
 * @param lcd      Initialized BMGR LCD panel and IO handles.
 * @param lcd_cfg  BMGR LCD device configuration (bus subtype, physical dimensions).
 * @param lvgl_cfg Board-specific LVGL display policy from `board_decives.yaml`.
 * @return Pointer to the registered `lv_display_t` instance, or NULL on failure.
 */
static lv_display_t *board_lvgl_register_display(const dev_display_lcd_handles_t *lcd,
    const dev_display_lcd_config_t *lcd_cfg,
    const dev_custom_lvgl_displays_t *lvgl_cfg)
{
    assert(lcd != NULL);
    assert(lcd_cfg != NULL);
    assert(lvgl_cfg != NULL);

#if CONFIG_OPENHASP_LVGL_BUFFER_SIZE < 16384
    const uint32_t total_buffer_size = 16384;
#else
    const uint32_t total_buffer_size = CONFIG_OPENHASP_LVGL_BUFFER_SIZE;
#endif

    const esp_lv_adapter_rotation_t rotation = board_lvgl_rotation_from_degrees(lvgl_cfg->rotation);
    const uint16_t bytes_per_pixel = lv_color_format_get_size(LV_COLOR_FORMAT_NATIVE);
    const bool is_swapped = (rotation == ESP_LV_ADAPTER_ROTATE_90) || (rotation == ESP_LV_ADAPTER_ROTATE_270);
    const uint16_t logical_width = is_swapped ? lcd_cfg->lcd_height : lcd_cfg->lcd_width;
    const uint16_t logical_height = is_swapped ? lcd_cfg->lcd_width : lcd_cfg->lcd_height;

    uint16_t buffer_height = total_buffer_size / (logical_width * bytes_per_pixel);
    if (buffer_height == 0) {
        buffer_height = 1;
    } else if (buffer_height > logical_height) {
        buffer_height = logical_height;
    }

#if CONFIG_SOC_PPA_SUPPORTED
    const bool enable_ppa_accel = true;
#else
    const bool enable_ppa_accel = false;
#endif

/*
 * SPI/I80/PARLIO use the "OTHER" adapter path.
 *
 * This is also the path used by the adapter for SPI/I2C/I80/QSPI.
 */
#if CONFIG_ESP_BOARD_DEV_DISPLAY_LCD_SUB_PARLIO_SUPPORT == 1 || \
    CONFIG_ESP_BOARD_DEV_DISPLAY_LCD_SUB_I80_SUPPORT == 1 || CONFIG_ESP_BOARD_DEV_DISPLAY_LCD_SUB_SPI_SUPPORT == 1

    if (strcmp(lcd_cfg->sub_type, ESP_BOARD_DEVICE_LCD_SUB_TYPE_SPI) == 0 ||
        strcmp(lcd_cfg->sub_type, ESP_BOARD_DEVICE_LCD_SUB_TYPE_I80) == 0 ||
        strcmp(lcd_cfg->sub_type, ESP_BOARD_DEVICE_LCD_SUB_TYPE_PARLIO) == 0) {
        esp_lv_adapter_display_config_t disp_cfg;

        // Enable double buffering only for standard 1-bit SPI where DMA transfer time
        // benefits from CPU/DMA pipelining (and total buffer is at least 16 KB).
        bool is_standard_spi = false;
#if CONFIG_ESP_BOARD_DEV_DISPLAY_LCD_SUB_SPI_SUPPORT == 1
        if (strcmp(lcd_cfg->sub_type, ESP_BOARD_DEVICE_LCD_SUB_TYPE_SPI) == 0) {
            is_standard_spi = !lcd_cfg->sub_cfg.spi.io_spi_config.flags.quad_mode &&
                              !lcd_cfg->sub_cfg.spi.io_spi_config.flags.octal_mode;
        }
#endif
        // only enable double_buffer for slow SPI panels and over 16kB buffers
        const bool double_buffer = is_standard_spi && (total_buffer_size >= 16384);
        buffer_height = double_buffer ? (buffer_height / 2) : buffer_height;
        if (buffer_height == 0) {
            buffer_height = 1;
        }

#if CONFIG_SPIRAM && 0
        // use_psram = false below 40Kb unifies every single display interface onto the fastest
        // rendering path. Note: double_buffer can allocate two buffers of buffer_size!
        const bool use_psram = total_buffer_size > 40000 && (heap_caps_get_total_size(MALLOC_CAP_SPIRAM) > 0);
        if (use_psram) {
            disp_cfg = ESP_LV_ADAPTER_DISPLAY_SPI_WITH_PSRAM_DEFAULT_CONFIG(lcd->panel_handle,
                lcd->io_handle,
                lcd_cfg->lcd_width,
                lcd_cfg->lcd_height,
                rotation);
        } else
#endif
        {
            disp_cfg = ESP_LV_ADAPTER_DISPLAY_SPI_WITHOUT_PSRAM_DEFAULT_CONFIG(lcd->panel_handle,
                lcd->io_handle,
                lcd_cfg->lcd_width,
                lcd_cfg->lcd_height,
                rotation);
        }

        /*
         * Override the adapter's default buffer policy with the board policy.
         */
        disp_cfg.profile.enable_ppa_accel = enable_ppa_accel;
        disp_cfg.profile.buffer_height = buffer_height;
        disp_cfg.profile.require_double_buffer = double_buffer;  // only enabled for slow SPI panels!

        /*
         * OTHER interfaces only support NONE tearing avoidance.
         */
        disp_cfg.tear_avoid_mode = ESP_LV_ADAPTER_TEAR_AVOID_MODE_NONE;

        return esp_lv_adapter_register_display(&disp_cfg);
    }
#endif

    /*
     * RGB panel.
     */
    if (strcmp(lcd_cfg->sub_type, ESP_BOARD_DEVICE_LCD_SUB_TYPE_RGB) == 0) {
// #if CONFIG_BOARD_LVGL_USE_RGB
#if CONFIG_ESP_BOARD_DEV_DISPLAY_LCD_SUB_RGB_SUPPORT
        esp_lv_adapter_display_config_t disp_cfg = ESP_LV_ADAPTER_DISPLAY_RGB_DEFAULT_CONFIG(lcd->panel_handle,
            lcd->io_handle,
            lcd_cfg->lcd_width,
            lcd_cfg->lcd_height,
            rotation);

        disp_cfg.profile.enable_ppa_accel = enable_ppa_accel;
        disp_cfg.profile.buffer_height = buffer_height;
        disp_cfg.profile.require_double_buffer = false;
        // The main draw buffer is always allocated in SRAM by the RGB/MIPI driver.
        // No separate rotation scratch buffer is allocated for RGB/MIPI partial modes—rotation
        // happens during the copy/PPA blit into the PSRAM panel framebuffers!
        disp_cfg.profile.use_psram = false;  // flag is ignored for RGB/MIPI

        return esp_lv_adapter_register_display(&disp_cfg);
#else
        ESP_LOGE(TAG,
            "LCD '%s' is RGB, but "
            "ESP_BOARD_DEV_DISPLAY_LCD_SUB_RGB_SUPPORT is disabled",
            lvgl_cfg->lcd);
        return NULL;
#endif
    }

    /*
     * RGB panel controlled through 3-wire SPI.
     *
     * The adapter treats this as the RGB display path.
     */
    if (strcmp(lcd_cfg->sub_type, ESP_BOARD_DEVICE_LCD_SUB_TYPE_RGB_3WIRE_SPI) == 0) {
// #if CONFIG_BOARD_LVGL_USE_RGB_3WIRE_SPI
#if CONFIG_ESP_BOARD_DEV_DISPLAY_LCD_SUB_RGB_3WIRE_SPI_SUPPORT
        esp_lv_adapter_display_config_t disp_cfg = ESP_LV_ADAPTER_DISPLAY_RGB_DEFAULT_CONFIG(lcd->panel_handle,
            lcd->io_handle,
            lcd_cfg->lcd_width,
            lcd_cfg->lcd_height,
            rotation);

        disp_cfg.profile.enable_ppa_accel = enable_ppa_accel;
        disp_cfg.profile.buffer_height = buffer_height;
        disp_cfg.profile.require_double_buffer = false;
        // The main draw buffer is always allocated in SRAM by the RGB/MIPI driver.
        // No separate rotation scratch buffer is allocated for RGB/MIPI partial modes—rotation
        // happens during the copy/PPA blit into the PSRAM panel framebuffers!
        disp_cfg.profile.use_psram = false;  // flag is ignored for RGB/MIPI

        return esp_lv_adapter_register_display(&disp_cfg);
#else
        ESP_LOGE(TAG,
            "LCD '%s' is RGB 3-wire SPI, but "
            "ESP_BOARD_DEV_DISPLAY_LCD_SUB_RGB_3WIRE_SPI_SUPPORT is disabled",
            lvgl_cfg->lcd);
        return NULL;
#endif
    }

    /*
     * MIPI DSI.
     */
    if (strcmp(lcd_cfg->sub_type, ESP_BOARD_DEVICE_LCD_SUB_TYPE_DSI) == 0) {
// #if CONFIG_BOARD_LVGL_USE_DSI
#if CONFIG_ESP_BOARD_DEV_DISPLAY_LCD_SUB_DSI_SUPPORT
        esp_lv_adapter_display_config_t disp_cfg = ESP_LV_ADAPTER_DISPLAY_MIPI_DEFAULT_CONFIG(lcd->panel_handle,
            lcd->io_handle,
            lcd_cfg->lcd_width,
            lcd_cfg->lcd_height,
            rotation);

        disp_cfg.profile.enable_ppa_accel = enable_ppa_accel;
        disp_cfg.profile.buffer_height = buffer_height;
        disp_cfg.profile.require_double_buffer = false;
        // The main draw buffer is always allocated in SRAM by the RGB/MIPI driver.
        // No separate rotation scratch buffer is allocated for RGB/MIPI partial modes—rotation
        // happens during the copy/PPA blit into the PSRAM panel framebuffers!
        disp_cfg.profile.use_psram = false;  // flag is ignored for RGB/MIPI

        return esp_lv_adapter_register_display(&disp_cfg);

#else
        ESP_LOGE(TAG,
            "LCD '%s' is MIPI DSI, but "
            "ESP_BOARD_DEV_DISPLAY_LCD_SUB_DSI_SUPPORT is disabled",
            lvgl_cfg->lcd);
        return NULL;
#endif
    }

    ESP_LOGE(TAG, "LCD '%s' has unsupported subtype '%s'", lvgl_cfg->lcd, lcd_cfg->sub_type);
    return NULL;
}

static esp_err_t board_lvgl_create_lv_display(board_lvgl_display_t *d)
{
    dev_display_lcd_handles_t *lcd_handles;
    dev_display_lcd_config_t *lcd_cfg;
    const char *lcd_name = static_cast<const char *>(d->lvgl_cfg->lcd);

    // Resolve the LCD device handle and configuration from BMGR.
    esp_err_t ret = board_lvgl_get_device_handle(lcd_name, (void **)&lcd_handles);
    if (ret != ESP_OK) {
        return ret;
    }

    ret = esp_board_manager_get_device_config(lcd_name, (void **)&lcd_cfg);
    if (ret != ESP_OK) {
        return ret;
    }

    // Create the LVGL display object using the resolved LCD handles and configuration.
    d->lv_display = board_lvgl_register_display(lcd_handles, lcd_cfg, d->lvgl_cfg);
    if (!d->lv_display) {
        return ESP_FAIL;
    }

    /*
     * esp_lv_adapter owns LVGL user_data.
     * driver_data is our application-owned context.
     */
    lv_display_set_driver_data(d->lv_display, d);

    return ESP_OK;
}

static esp_err_t board_lvgl_display_create(const dev_custom_lvgl_displays_t *lvgl_cfg, board_lvgl_display_t **out)
{
    if (!lvgl_cfg || !out) {
        return ESP_ERR_INVALID_ARG;
    }

    *out = NULL;

    board_lvgl_display_t *d = (board_lvgl_display_t *)calloc(1, sizeof(*d));
    if (d) {
        d->lvgl_cfg = lvgl_cfg;
    } else {
        return ESP_ERR_NO_MEM;
    }

    esp_err_t ret = board_lvgl_create_lv_display(d);
    if (ret != ESP_OK) {
        goto fail;
    }

#if CONFIG_ESP_BOARD_DEV_LCD_TOUCH_SUPPORT == 1
    ret = board_lvgl_attach_touch(d);
    if (ret != ESP_OK) {
        goto fail;
    }
#endif

    ret = board_lvgl_attach_backlight(d);
    if (ret != ESP_OK) {
        goto fail;
    }

    *out = d;
    return ESP_OK;

fail:
    /*
     * TODO: if the LVGL display was successfully created,
     * delete it before freeing d.
     */
    free(d);
    return ret;
}

/*
 * Public entry point.
 *
 * BMGR must already have been initialized before this function is called,
 * because the LCD and touch handles are obtained from BMGR.
 */
esp_err_t board_lvgl_init(void)
{
    dev_custom_lvgl_config_t *cfg = NULL;
    esp_err_t ret = esp_board_manager_get_device_config("lvgl", (void **)&cfg);
    if (ret != ESP_OK) {
        return ret;
    } else if (!cfg) {
        return ESP_ERR_INVALID_STATE;
    }

    // Initialize the LVGL adapter with default configuration.
    esp_lv_adapter_config_t adapter_cfg = ESP_LV_ADAPTER_DEFAULT_CONFIG();
    ret = esp_lv_adapter_init(&adapter_cfg);
    if (ret != ESP_OK) {
        return ret;
    }

    // Create and register each LVGL display defined in the board configuration.
    for (size_t i = 0; i < BOARD_LVGL_ARRAY_SIZE(cfg->displays); ++i) {
        const dev_custom_lvgl_displays_t *lvgl_cfg = &cfg->displays[i];

        if (!lvgl_cfg->lcd || !lvgl_cfg->lcd[0]) {
            continue;  // Skip empty display entries.
        }

        board_lvgl_display_t *d = NULL;
        ret = board_lvgl_display_create(lvgl_cfg, &d);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Failed to create LVGL display '%s': %s", lvgl_cfg->lcd, esp_err_to_name(ret));
            return ret;
        }

        ESP_LOGI(TAG, "LVGL display #%zu '%s' initialized", i, lvgl_cfg->lcd);
    }

    return esp_lv_adapter_start();
}
