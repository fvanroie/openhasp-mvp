#pragma once

#include "HaspProperties.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace HaspColors {

inline bool from_json(JsonVariantConst input, lv_color_t &color)
{
    if (!input.is<const char *>()) {
        return false;
    }

    const char *str = input.as<const char *>();
    if (str == nullptr || str[0] != '#') {
        return false;
    }

    char *end = nullptr;
    const unsigned long rgb = std::strtoul(str + 1, &end, 16);

    if (end == str + 1 || *end != '\0' || rgb > 0xFFFFFFUL) {
        return false;
    }

    color = lv_color_hex(static_cast<uint32_t>(rgb));
    return true;
}

inline void to_json(lv_color_t color, JsonVariant output)
{
    char buffer[8];
    const uint32_t rgb = lv_color_to_u32(color) & 0xFFFFFFU;
    std::snprintf(buffer, sizeof(buffer), "#%06X", static_cast<unsigned int>(rgb));
    output.set(buffer);
}

inline bool decode_color(lv_property_t &prop, JsonVariantConst input, const char * /*name*/)
{
    return from_json(input, prop.color);
}

inline bool encode_color(const lv_property_t &prop, JsonVariant output, const char * /*name*/)
{
    to_json(prop.color, output);
    return true;
}

inline const HaspProperties::Mapping property_handlers[] = {
    { LV_STYLE_BG_COLOR, decode_color, encode_color },
    { LV_STYLE_BORDER_COLOR, decode_color, encode_color },
    { LV_STYLE_OUTLINE_COLOR, decode_color, encode_color },
    { LV_STYLE_SHADOW_COLOR, decode_color, encode_color },
};

inline const size_t property_handler_count = sizeof(property_handlers) / sizeof(property_handlers[0]);

}  // namespace HaspColors