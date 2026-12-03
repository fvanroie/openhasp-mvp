#pragma once

#include "esp_err.h"
#include "esp_lv_adapter.h"  // Include the ESP32 LVGL adapter header for LVGL integration

struct HaspParseContext
{
    lv_obj_t *current_page = nullptr;

    virtual ~HaspParseContext() = default;

    virtual esp_err_t lock()
    {
        return ESP_OK;
    }

    virtual void unlock()
    {}

    virtual bool is_locked() const
    {
        return false;
    }

    bool set_lock(bool state)
    {
        bool previous = is_locked();

        if (state)
            lock();
        else
            unlock();

        return previous;
    }

    void restore_lock(bool previous)
    {
        set_lock(previous);
    }

    HaspParseContext() = default;

    HaspParseContext(const HaspParseContext &) = delete;
    HaspParseContext &operator=(const HaspParseContext &) = delete;
};

struct HaspTaskParseContext : HaspParseContext
{
    esp_err_t lock() override
    {
        if (locked)
            return ESP_OK;

        esp_err_t err = esp_lv_adapter_lock(-1);

        if (err == ESP_OK)
            locked = true;

        return err;
    }

    void unlock() override
    {
        if (locked) {
            esp_lv_adapter_unlock();
            locked = false;
        }
    }

    bool is_locked() const override
    {
        return locked;
    }

    ~HaspTaskParseContext() override
    {
        unlock();
    }

  private:
    bool locked = false;
};

struct HaspLvglParseContext : HaspParseContext
{
    bool is_locked() const override
    {
        return true;
    }
};

#define HASP_LOCK_GUARD(context, result)                                           \
    HaspLockGuard guard(context);                                                  \
    if (!guard.ok()) {                                                             \
        ESP_LOGE(TAG,                                                              \
            "LVGL lock failed in %s:%u: %s",                                       \
            __FUNCTION__,                                                          \
            (unsigned)__LINE__,                                                    \
            esp_err_to_name(guard.error_code()));                                  \
        return result;                                                             \
    } else {                                                                       \
        ESP_LOGD(TAG, "LVGL lock set in %s:%u", __FUNCTION__, (unsigned)__LINE__); \
    }

class HaspLockGuard {
  public:
    explicit HaspLockGuard(HaspParseContext &context)
        : context(context), previous(context.is_locked()), error(context.lock())
    {}

    ~HaspLockGuard()
    {
        if (error == ESP_OK)
            context.restore_lock(previous);
    }

    bool ok() const
    {
        return error == ESP_OK;
    }

    esp_err_t error_code() const
    {
        return error;
    }

    HaspLockGuard(const HaspLockGuard &) = delete;
    HaspLockGuard &operator=(const HaspLockGuard &) = delete;

  private:
    HaspParseContext &context;
    bool previous;
    esp_err_t error;
};