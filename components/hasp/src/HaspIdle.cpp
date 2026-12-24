#include "HaspIdle.hpp"
#include "Hasp.hpp"
#include "esp_log.h"

static const char *TAG = "IDLE";

HaspIdle::HaspIdle(Hasp &parent, HaspBacklight &backlight) : parent(parent), backlight(backlight)
{}

HaspIdle::~HaspIdle()
{
    if (_timer) {
        lv_timer_delete(_timer);
        _timer = nullptr;
    }
}

void HaspIdle::init(lv_display_t *disp, esp_lcd_panel_handle_t panel)
{
    _disp = disp;
    _panel = panel;

    if (_disp) {
        lv_obj_t *sys_layer = lv_display_get_layer_sys(_disp);
        if (sys_layer) {
            lv_obj_add_event_cb(sys_layer, &HaspIdle::firstTouchEventCb, LV_EVENT_ALL, this);
        }
    }

    _timer = lv_timer_create(&HaspIdle::timerCb, 1000, this);
}

void HaspIdle::setTimeouts(uint32_t short_sec, uint32_t long_sec)
{
    _dimTimeoutMs = short_sec * 1000;
    _sleepTimeoutMs = long_sec * 1000;
}

void HaspIdle::setBrightnessLevels(uint8_t active_percent, uint8_t dim_percent)
{
    _activeBrightness = active_percent;
    _dimBrightness = dim_percent;
    if (getLogicalState() == State::ACTIVE) {
        backlight.fadeTo(_activeBrightness, 200);
    } else if (getLogicalState() == State::DIMMED) {
        backlight.fadeTo(_dimBrightness, 200);
    }
}

void HaspIdle::setWakeupTouchEnabled(bool en)
{
    _wakeupTouchEnabled = en;
    if (!en) {
        applyWakeupTouchLayer(false);
    }
}

void HaspIdle::setSleepState(State target_state)
{
    switch (target_state) {
        case State::OFF:
        case State::FADING_OFF:
            _sleepOffsetMs = _dimTimeoutMs + _sleepTimeoutMs;
            break;
        case State::DIMMED:
        case State::FADING_DIM:
            _sleepOffsetMs = _dimTimeoutMs;
            break;
        case State::ACTIVE:
        case State::FADING_IN:
            _sleepOffsetMs = 0;
            break;
    }

    if (_disp) {
        lv_display_trigger_activity(_disp);
        _lastRawIdleMs = lv_display_get_inactive_time(_disp);
    }
    update();
}

HaspIdle::State HaspIdle::getLogicalState() const
{
    switch (_state) {
        case State::FADING_OFF:
        case State::OFF:
            return State::OFF;
        case State::FADING_DIM:
        case State::DIMMED:
            return State::DIMMED;
        case State::FADING_IN:
        case State::ACTIVE:
        default:
            return State::ACTIVE;
    }
}

void HaspIdle::update()
{
    if (!_disp)
        return;

    uint32_t raw_idle_ms = lv_display_get_inactive_time(_disp);
    if (raw_idle_ms < _lastRawIdleMs) {
        _sleepOffsetMs = 0;  // Real user input occurred
    }
    _lastRawIdleMs = raw_idle_ms;

    uint32_t idle_ms = raw_idle_ms + _sleepOffsetMs;
    uint32_t total_long_ms = (_dimTimeoutMs > 0) ? (_dimTimeoutMs + _sleepTimeoutMs) : _sleepTimeoutMs;

    if (_sleepTimeoutMs > 0 && idle_ms >= total_long_ms) {
        if (_state != State::OFF && _state != State::FADING_OFF) {
            if (_wakeupTouchEnabled)
                applyWakeupTouchLayer(true);
            transitionTo(State::FADING_OFF);
        }
    } else if (_dimTimeoutMs > 0 && idle_ms >= _dimTimeoutMs) {
        if (_state != State::DIMMED && _state != State::FADING_DIM) {
            if (_wakeupTouchEnabled)
                applyWakeupTouchLayer(true);
            transitionTo(State::FADING_DIM);
        }
    } else {
        if (_state != State::ACTIVE && _state != State::FADING_IN) {
            applyWakeupTouchLayer(false);
            transitionTo(State::FADING_IN);
        }
    }
}

void HaspIdle::transitionTo(State next_state)
{
    if (_state == next_state)
        return;

    uint8_t target = _activeBrightness;
    uint32_t duration = 250;

    switch (next_state) {
        case State::FADING_IN:
            if (_state == State::OFF && _panel) {
                esp_lcd_panel_disp_on_off(_panel, true);
            }
            target = _activeBrightness;
            duration = 250;
            break;
        case State::FADING_DIM:
            target = _dimBrightness;
            duration = 500;
            break;
        case State::FADING_OFF:
            target = 0;
            duration = 500;
            break;
        default:
            return;
    }

    _state = next_state;
    // Pass `this` as cb_user_data so fadeCompletedCb receives HaspIdle*
    backlight.fadeTo(target, duration, &HaspIdle::fadeCompletedCb, this);
}

void HaspIdle::applyWakeupTouchLayer(bool en)
{
    if (!_disp)
        return;
    lv_obj_t *layer = lv_display_get_layer_sys(_disp);
    if (!layer)
        return;

    if (lv_obj_is_clickable(layer) != en) {
        lv_obj_set_clickable(layer, en);
    }
}

// --- Static C Trampolines ---

void HaspIdle::timerCb(lv_timer_t *timer)
{
    auto *self = static_cast<HaspIdle *>(lv_timer_get_user_data(timer));
    if (self)
        self->update();
}

void HaspIdle::fadeCompletedCb(lv_anim_t *a)
{
    // Retrieve HaspIdle* from a->user_data (a->var points to HaspBacklight*)
    auto *self = static_cast<HaspIdle *>(lv_anim_get_user_data(a));
    if (!self)
        return;

    if (self->_state == State::FADING_DIM) {
        self->_state = State::DIMMED;
    } else if (self->_state == State::FADING_OFF) {
        self->_state = State::OFF;
        self->backlight.setPower(false);
        if (self->_panel) {
            esp_lcd_panel_disp_on_off(self->_panel, false);
        }
    } else if (self->_state == State::FADING_IN) {
        self->_state = State::ACTIVE;
    }
}

void HaspIdle::firstTouchEventCb(lv_event_t *e)
{
    auto *self = static_cast<HaspIdle *>(lv_event_get_user_data(e));
    if (!self)
        return;

    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        self->_sleepOffsetMs = 0;
        lv_display_trigger_activity(self->_disp);
        if (self->_state != State::ACTIVE && self->_state != State::FADING_IN) {
            self->transitionTo(State::FADING_IN);
        }
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        self->applyWakeupTouchLayer(false);
    }
}
