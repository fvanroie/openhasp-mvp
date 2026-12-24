#include "HaspBacklight.hpp"
#include "Hasp.hpp"
#include "driver/ledc.h"
#include "esp_board_device.h"
#include "esp_board_manager.h"
#include "esp_board_manager_includes.h"
#include "esp_log.h"
#include <string.h>

#if CONFIG_ESP_BOARD_DEV_LEDC_CTRL_SUPPORT
#include "dev_ledc_ctrl.h"
#include "periph_ledc.h"
#endif

static const char *TAG = "BLGT";

#if CONFIG_ESP_BOARD_DEV_LEDC_CTRL_SUPPORT
const HaspBacklight::Ops HaspBacklight::s_ledcOps = {
    .hwSetBrightness = &HaspBacklight::ledcHwSetBrightness,
    .hwSetPower = &HaspBacklight::bmgrDefaultSetPower,
};
#endif

const HaspBacklight::Ops HaspBacklight::s_binaryOps = {
    .hwSetBrightness = &HaspBacklight::binaryHwSetBrightness,
    .hwSetPower = &HaspBacklight::bmgrDefaultSetPower,
};

HaspBacklight::HaspBacklight(Hasp &parent) : parent(parent)
{}

HaspBacklight::~HaspBacklight()
{
    lv_anim_delete(this, &HaspBacklight::animExecCb);
}

esp_err_t HaspBacklight::init(const char *dev_name)
{
    if (!dev_name)
        return ESP_ERR_INVALID_ARG;
    _devName = dev_name;
    _ops = nullptr;

    // 1. Fetch the raw device handle
    void *raw_handle = nullptr;
    if (esp_board_manager_get_device_handle(dev_name, &raw_handle) != ESP_OK || !raw_handle) {
        ESP_LOGW(TAG, "Backlight device '%s' not found", dev_name);
        return ESP_ERR_NOT_FOUND;
    }

    // 2. Look up the wrapper descriptor containing `.type`
    const esp_board_device_handle_t *dev_info = esp_board_device_find_by_handle(raw_handle);
    if (!dev_info || !dev_info->type) {
        return ESP_ERR_NOT_FOUND;
    }

    // 3. Dispatch on `dev_info->type`
    if (strcmp(dev_info->type, "ledc_ctrl") == 0) {
        #if CONFIG_ESP_BOARD_DEV_LEDC_CTRL_SUPPORT
        dev_ledc_ctrl_config_t *dev_cfg = nullptr;
        esp_board_manager_get_device_config(dev_name, (void **)&dev_cfg);
        esp_board_periph_get_config(dev_cfg->ledc_name, &_hwHandle);

        _ops = &s_ledcOps;
        _brightness = dev_cfg->default_percent;
        _power = (dev_cfg->default_percent > 0);
        #endif
    } else if (strcmp(dev_info->type, "power_ctrl") == 0 || strcmp(dev_info->type, "gpio_ctrl") == 0) {
        _ops = &s_binaryOps;
        _brightness = 100;
        _power = true;
    } else {
        ESP_LOGW(TAG, "Unsupported backlight device type '%s'", dev_info->type);
        return ESP_ERR_NOT_SUPPORTED;
    }

    return ESP_OK;
}

esp_err_t HaspBacklight::setPower(bool on)
{
    if (!_ops)
        return ESP_ERR_INVALID_STATE;
    if (_power == on)
        return ESP_OK;

    if (on) {
        _ops->hwSetBrightness(this, _brightness);
    }

    esp_err_t err = _ops->hwSetPower(this, on);
    if (err == ESP_OK) {
        _power = on;
    }
    return err;
}

esp_err_t HaspBacklight::setBrightness(uint8_t percent)
{
    if (!_ops)
        return ESP_ERR_INVALID_STATE;
    if (percent > 100)
        percent = 100;

    if (percent == 0) {
        _ops->hwSetBrightness(this, 0);  // Drive PWM duty to 0 first!
        return setPower(false);
    }

    esp_err_t err = _ops->hwSetBrightness(this, percent);
    if (err == ESP_OK) {
        _brightness = percent;
        if (!_power) {
            err = setPower(true);
        }
    }
    return err;
}

void HaspBacklight::fadeTo(
    uint8_t target_percent, uint32_t duration_ms, lv_anim_completed_cb_t on_complete, void *cb_user_data)
{
    lv_anim_delete(this, &HaspBacklight::animExecCb);

    uint8_t current = getBrightness();
    if (duration_ms == 0 || current == target_percent) {
        setBrightness(target_percent);
        if (on_complete) {
            lv_anim_t dummy;
            lv_anim_init(&dummy);
            dummy.var = this;
            dummy.user_data = cb_user_data;
            on_complete(&dummy);
        }
        return;
    }

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, this);
    lv_anim_set_user_data(&a, cb_user_data);
    lv_anim_set_exec_cb(&a, &HaspBacklight::animExecCb);
    lv_anim_set_completed_cb(&a, on_complete);
    lv_anim_set_values(&a, current, target_percent);
    lv_anim_set_duration(&a, duration_ms);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);
}

// --- Static C Trampolines ---

void HaspBacklight::animExecCb(void *var, int32_t v)
{
    auto *self = static_cast<HaspBacklight *>(var);
    if (self) {
        self->setBrightness(static_cast<uint8_t>(v));
    }
}

esp_err_t HaspBacklight::bmgrDefaultSetPower(HaspBacklight *self, bool on)
{
    return esp_board_device_power_ctrl(self->_devName, on);
}

#if CONFIG_ESP_BOARD_DEV_LEDC_CTRL_SUPPORT
esp_err_t HaspBacklight::ledcHwSetBrightness(HaspBacklight *self, uint8_t percent)
{
    auto *cfg = static_cast<periph_ledc_config_t *>(self->_hwHandle);
    uint32_t max_duty = (1 << static_cast<uint32_t>(cfg->duty_resolution)) - 1;
    uint32_t duty = (percent * max_duty) / 100;

    ESP_ERROR_CHECK_WITHOUT_ABORT(ledc_set_duty(cfg->handle.speed_mode, cfg->handle.channel, duty));
    return ledc_update_duty(cfg->handle.speed_mode, cfg->handle.channel);
}
#endif

esp_err_t HaspBacklight::binaryHwSetBrightness(HaspBacklight *self, uint8_t percent)
{
    return ESP_OK;
}
