
#include "props/HaspEnums.hpp"

#include "esp_log.h"
#include <cstdio>
#include <cstring>
#include <strings.h>

#include <ArduinoJson.h>

namespace HaspEnums {

static const char *TAG = "ENUM";

bool decode(const char *input, const Mapping *table, size_t count, int32_t &out_value)
{
    if (!input || !table) {
        return false;
    }

    for (size_t i = 0; i < count; ++i) {
        if (table[i].name && strcasecmp(input, table[i].name) == 0) {
            out_value = table[i].value;
            return true;
        }
    }

    return false;
}

bool encode(int32_t value, const Mapping *table, size_t count, const char *&out_name)
{
    if (!table) {
        return false;
    }

    for (size_t i = 0; i < count; ++i) {
        if (table[i].value == value && table[i].name) {
            out_name = table[i].name;
            return true;
        }
    }

    return false;
}

bool apply_property(lv_property_t &prop, uint32_t prop_id, const char *str, const Mapping *table, size_t count)
{
    int32_t value;

    if (!decode(str, table, count, value)) {
        log_allowed_values(str, table, count);
        return false;
    }

    prop.id = prop_id;
    prop.num = value;
    return true;
}

bool serialize_property(const lv_property_t &prop, const Mapping *table, size_t count, const char *&out_str)
{
    return encode(prop.num, table, count, out_str);
}

void log_allowed_values(const char *input, const Mapping *table, size_t count, bool include_aliases)
{
    if (!table) {
        return;
    }

    char buffer[256];

    int written = snprintf(buffer, sizeof(buffer), "Invalid value '%s'. Allowed: ", input ? input : "(null)");

    size_t pos = written > 0 ? static_cast<size_t>(written) : 0;

    if (pos >= sizeof(buffer)) {
        pos = sizeof(buffer) - 1;
    }

    bool first = true;

    for (size_t i = 0; i < count; ++i) {
        if (!table[i].name) {
            continue;
        }

        bool canonical = true;

        for (size_t j = 0; j < i; ++j) {
            if (table[j].value == table[i].value) {
                canonical = false;
                break;
            }
        }

        if (!include_aliases && !canonical) {
            continue;
        }

        if (pos >= sizeof(buffer) - 1) {
            break;
        }

        written = snprintf(buffer + pos, sizeof(buffer) - pos, "%s%s", first ? "" : ", ", table[i].name);

        if (written < 0 || static_cast<size_t>(written) >= sizeof(buffer) - pos) {
            break;
        }

        pos += static_cast<size_t>(written);
        first = false;
    }

    ESP_LOGW(TAG, "%s", buffer);
}

bool decode_enum(lv_property_t &prop,
    JsonVariantConst value,
    const char *prop_name,
    const char *enum_name,
    const Mapping *table,
    size_t count)
{
    if (!value.is<const char *>()) {
        ESP_LOGW(TAG, "Property %s expects an %s string", prop_name, enum_name);
        return false;
    }

    int32_t decoded;
    const char *input = value.as<const char *>();

    if (!decode(input, table, count, decoded)) {
        ESP_LOGW(TAG, "Invalid %s for %s", enum_name, prop_name);
        log_allowed_values(input, table, count, false);
        return false;
    }

    prop.num = decoded;
    return true;
}

}  // namespace HaspEnums
