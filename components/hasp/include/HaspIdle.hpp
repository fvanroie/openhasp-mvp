#pragma once

#include "HaspBacklight.hpp"
#include "esp_lcd_panel_ops.h"
#include "lvgl.h"
#include <stdbool.h>
#include <stdint.h>

class Hasp;

/**
 * @brief Display inactivity and power-saving state machine.
 *
 * Monitors LVGL display inactivity, manages smooth brightness transitions between
 * active, short-sleep (dimmed), and long-sleep (off) states via `HaspBacklight`,
 * sequences `esp_lcd` panel sleep states, and optionally swallows the first wake-up
 * touch using the display's system layer.
 */
class HaspIdle {
  public:
    /**
     * @brief Display power management states (steady and transient fading).
     */
    enum class State : uint8_t {
        ACTIVE = 0, /**< Normal active operation (`HASP_SLEEP_OFF`) */
        FADING_DIM, /**< Animating brightness down to dimmed setpoint */
        DIMMED,     /**< Short sleep / dimmed steady state (`HASP_SLEEP_SHORT`) */
        FADING_OFF, /**< Animating brightness down to 0% before power cut */
        OFF,        /**< Long sleep / backlight & panel off (`HASP_SLEEP_LONG`) */
        FADING_IN   /**< Waking up and animating brightness to active setpoint */
    };

    /**
     * @brief Construct a new HaspIdle manager.
     *
     * @param[in] parent    Reference to the owning Hasp application instance.
     * @param[in] backlight Reference to the display's `HaspBacklight` controller.
     */
    HaspIdle(Hasp &parent, HaspBacklight &backlight);

    /**
     * @brief Destroy the HaspIdle manager and delete its periodic LVGL poll timer.
     */
    ~HaspIdle();

    /**
     * @brief Bind the idle manager to an LVGL display and optional `esp_lcd` panel.
     *
     * Attaches the first-touch wake filter to the display's `sys_layer` and starts
     * the periodic inactivity polling `lv_timer_t`. Must be called within the LVGL
     * task/lock context.
     *
     * @param[in] disp  Pointer to the target `lv_display_t`.
     * @param[in] panel Optional `esp_lcd_panel_handle_t` to toggle via
     *                  `esp_lcd_panel_disp_on_off()` when entering/exiting `State::OFF`.
     */
    void init(lv_display_t *disp, esp_lcd_panel_handle_t panel = nullptr);

    /**
     * @brief Configure inactivity timeouts for short (dim) and long (off) sleep.
     *
     * Setting a timeout to `0` disables that stage. When both are non-zero, long
     * sleep occurs at `short_sec + long_sec` seconds of total inactivity.
     *
     * @param[in] short_sec Seconds of inactivity before dimming (`0` = disabled).
     * @param[in] long_sec  Additional seconds before turning the screen off (`0` = disabled).
     */
    void setTimeouts(uint32_t short_sec, uint32_t long_sec);

    /**
     * @brief Set target brightness percentages for active and dimmed states.
     *
     * Immediately fades to the updated setpoint if the display is currently in
     * `State::ACTIVE` or `State::DIMMED`.
     *
     * @param[in] active_percent Brightness `[1, 100]` when active.
     * @param[in] dim_percent    Brightness `[0, 100]` when dimmed.
     */
    void setBrightnessLevels(uint8_t active_percent, uint8_t dim_percent);

    /**
     * @brief Enable or disable swallowing the first touch when waking from sleep.
     *
     * @param[in] en True to absorb the initial wake-up tap so underlying widgets
     *               are not accidentally clicked; false to pass touches through.
     */
    void setWakeupTouchEnabled(bool en);

    /**
     * @brief Jump-start the inactivity timer at a specific sleep state.
     *
     * Adjusts the internal idle time offset and resets LVGL's hardware inactivity
     * counter so the display immediately transitions to @p target_state while
     * continuing to count forward toward deeper sleep states.
     *
     * @param[in] target_state Desired starting state (`State::ACTIVE`, `State::DIMMED`,
     *                         or `State::OFF`).
     */
    void setSleepState(State target_state);

    /**
     * @brief Get the logical 3-state sleep status (`ACTIVE`, `DIMMED`, or `OFF`).
     *
     * Collapses transient fading states (`FADING_DIM`, `FADING_OFF`, `FADING_IN`)
     * into their destination steady states for external status reporting.
     *
     * @return Current logical `State`.
     */
    State getLogicalState() const;

  private:
    /**
     * @brief Evaluate elapsed inactivity time and trigger FSM state transitions.
     */
    void update();

    /**
     * @brief Transition the FSM into a transient fading state and start animation.
     *
     * Wakes the `esp_lcd` panel before ramping brightness up when exiting `State::OFF`.
     *
     * @param[in] next_state Target transient state (`FADING_IN`, `FADING_DIM`, or `FADING_OFF`).
     */
    void transitionTo(State next_state);

    /**
     * @brief Toggle clickability on the display's `sys_layer` to intercept touches.
     *
     * @param[in] en True to make `sys_layer` clickable; false to restore pass-through.
     */
    void applyWakeupTouchLayer(bool en);

    /**
     * @brief Static C trampoline for the periodic LVGL inactivity `lv_timer_t`.
     *
     * @param[in] timer Pointer to the `lv_timer_t` (`user_data` holds `HaspIdle*`).
     */
    static void timerCb(lv_timer_t *timer);

    /**
     * @brief Static C trampoline invoked when a `HaspBacklight::fadeTo()` animation finishes.
     *
     * Advances transient fading states to steady states, cuts backlight power, and
     * puts the `esp_lcd` panel into sleep mode upon reaching `State::OFF`.
     *
     * @param[in] a Pointer to the completed `lv_anim_t` (`user_data` holds `HaspIdle*`).
     */
    static void fadeCompletedCb(lv_anim_t *a);

    /**
     * @brief Static C trampoline for `sys_layer` touch events during sleep/dim states.
     *
     * Wakes the display on `LV_EVENT_PRESSED` and re-enables normal UI touch pass-through
     * once the finger lifts (`LV_EVENT_RELEASED` or `LV_EVENT_PRESS_LOST`).
     *
     * @param[in] e Pointer to the LVGL event (`user_data` holds `HaspIdle*`).
     */
    static void firstTouchEventCb(lv_event_t *e);

    Hasp &parent;
    HaspBacklight &backlight;

    lv_display_t *_disp = nullptr;
    esp_lcd_panel_handle_t _panel = nullptr;
    lv_timer_t *_timer = nullptr;

    State _state = State::ACTIVE;
    uint8_t _activeBrightness = 80;
    uint8_t _dimBrightness = 25;
    uint32_t _dimTimeoutMs = 15000;
    uint32_t _sleepTimeoutMs = 45000;
    uint32_t _sleepOffsetMs = 0;
    uint32_t _lastRawIdleMs = 0;
    bool _wakeupTouchEnabled = true;
};
