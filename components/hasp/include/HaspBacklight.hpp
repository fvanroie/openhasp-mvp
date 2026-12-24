#pragma once

#include "esp_err.h"
#include "lvgl.h"
#include <stdbool.h>
#include <stdint.h>

class Hasp;  // Forward declaration matching HaspColors pattern

/**
 * @brief Board-agnostic LCD backlight controller with smooth LVGL animation support.
 *
 * Abstracts heterogeneous ESP Board Manager backlight devices (e.g., `ledc_ctrl`,
 * `power_ctrl`, `gpio_ctrl`, or custom I2C/LDO drivers) behind a unified brightness
 * and power interface while caching state in memory.
 */
class HaspBacklight {
  public:
    /**
     * @brief Construct a new HaspBacklight instance.
     *
     * @param[in] parent Reference to the owning Hasp application instance.
     */
    explicit HaspBacklight(Hasp &parent);

    /**
     * @brief Destroy the HaspBacklight instance and cancel any active fade animations.
     */
    ~HaspBacklight();

    /**
     * @brief Initialize the backlight driver from ESP Board Manager.
     *
     * Queries the Board Manager registry for @p dev_name, detects its underlying
     * hardware type, binds the corresponding hardware operation callbacks, and
     * synchronizes the initial brightness and power state.
     *
     * @param[in] dev_name Name of the backlight device in `board_devices.yaml`
     *                     (e.g., `"lcd_brightness"`).
     *
     * @return
     *      - ESP_OK: Backlight initialized successfully.
     *      - ESP_ERR_INVALID_ARG: @p dev_name is null.
     *      - ESP_ERR_NOT_FOUND: Device @p dev_name was not found in Board Manager.
     *      - ESP_ERR_NOT_SUPPORTED: Device type has no registered backend handler.
     */
    esp_err_t init(const char *dev_name);

    /**
     * @brief Immediately set the backlight brightness percentage.
     *
     * Setting @p percent to 0 cuts physical power via setPower(false) without
     * overwriting the cached non-zero brightness setpoint. Setting @p percent > 0
     * automatically enables power if currently off.
     *
     * @param[in] percent Target brightness in the range `[0, 100]`. Values above
     *                    100 are clamped.
     *
     * @return
     *      - ESP_OK: Brightness updated successfully.
     *      - ESP_ERR_INVALID_STATE: Backlight has not been initialized.
     *      - Other `esp_err_t` codes propagated from the underlying hardware driver.
     */
    esp_err_t setBrightness(uint8_t percent);

    /**
     * @brief Immediately enable or disable physical power to the backlight.
     *
     * Skips redundant hardware writes if @p on matches the cached state. When
     * powering on, restores the last cached brightness setpoint before energizing
     * the power rail/enable pin to prevent brightness flashes.
     *
     * @param[in] on True to power on the backlight; false to power it off.
     *
     * @return
     *      - ESP_OK: Power state updated (or already in requested state).
     *      - ESP_ERR_INVALID_STATE: Backlight has not been initialized.
     *      - Other `esp_err_t` codes propagated from `esp_board_device_power_ctrl()`.
     */
    esp_err_t setPower(bool on);

    /**
     * @brief Get the current effective backlight brightness percentage.
     *
     * @return Cached brightness `[1, 100]` when powered on, or `0` if off or
     *         uninitialized.
     */
    uint8_t getBrightness() const
    {
        return _power ? _brightness : 0;
    }

    /**
     * @brief Get the current cached backlight power state.
     *
     * @return True if powered on; false if powered off or uninitialized.
     */
    bool getPower() const
    {
        return _power;
    }

    /**
     * @brief Smoothly animate backlight brightness to a target percentage.
     *
     * Cancels any in-progress fade animation on this instance and starts an
     * eased `lv_anim_t` transition over @p duration_ms. If @p duration_ms is 0
     * or the backlight is already at @p target_percent, applies immediately and
     * invokes @p on_complete synchronously.
     *
     * @param[in] target_percent Target brightness in the range `[0, 100]`.
     * @param[in] duration_ms    Fade duration in milliseconds.
     * @param[in] on_complete    Optional LVGL animation completion callback.
     * @param[in] cb_user_data   Optional user pointer attached to `a->user_data`
     *                           for @p on_complete.
     */
    void fadeTo(uint8_t target_percent,
        uint32_t duration_ms,
        lv_anim_completed_cb_t on_complete = nullptr,
        void *cb_user_data = nullptr);

  private:
    /**
     * @brief Hardware abstraction vtable for backend-specific operations.
     */
    struct Ops
    {
        esp_err_t (*hwSetBrightness)(HaspBacklight *self, uint8_t percent);
        esp_err_t (*hwSetPower)(HaspBacklight *self, bool on);
    };

    /**
     * @brief Static C trampoline invoked by LVGL's animation engine per step.
     *
     * @param[in] var Pointer to the `HaspBacklight` instance (`a->var`).
     * @param[in] v   Interpolated brightness value `[0, 100]`.
     */
    static void animExecCb(void *var, int32_t v);

    /**
     * @brief Default power backend routing through `esp_board_device_power_ctrl()`.
     *
     * @param[in] self Pointer to the `HaspBacklight` instance.
     * @param[in] on   True to enable power; false to disable power.
     * @return `ESP_OK` on success, or an error code from Board Manager.
     */
    static esp_err_t bmgrDefaultSetPower(HaspBacklight *self, bool on);

    /**
     * @brief LEDC PWM hardware backend updating channel duty cycle.
     *
     * @param[in] self    Pointer to the `HaspBacklight` instance.
     * @param[in] percent Target brightness percentage `[0, 100]`.
     * @return `ESP_OK` on success, or an error code from the LEDC driver.
     */
    static esp_err_t ledcHwSetBrightness(HaspBacklight *self, uint8_t percent);

    /**
     * @brief No-op brightness backend for binary on/off (GPIO/power_ctrl) backlights.
     *
     * @param[in] self    Pointer to the `HaspBacklight` instance.
     * @param[in] percent Target brightness percentage (ignored).
     * @return Always returns `ESP_OK`.
     */
    static esp_err_t binaryHwSetBrightness(HaspBacklight *self, uint8_t percent);

    static const Ops s_ledcOps;
    static const Ops s_binaryOps;

    Hasp &parent;
    const char *_devName = nullptr;
    void *_hwHandle = nullptr;
    const Ops *_ops = nullptr;
    uint8_t _brightness = 100;
    bool _power = false;
};
