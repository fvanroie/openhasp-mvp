// src/props/HaspCoords.hpp
#pragma once

#include "HaspProperties.hpp"
#include <cerrno>
#include <cstdlib>
#include <cstring>

namespace HaspCoords {

namespace detail {

inline bool parse_numeric_or_pct_coord(JsonVariantConst input, int32_t &out_coord)
{
    if (input.is<int64_t>() || input.is<int>()) {
        const int64_t num = input.as<int64_t>();
        if (num < LV_COORD_MIN || num > LV_COORD_MAX) {
            return false;
        }
        out_coord = static_cast<int32_t>(num);
        return true;
    }

    if (input.is<const char *>()) {
        const char *str = input.as<const char *>();
        if (str == nullptr || *str == '\0') {
            return false;
        }

        const size_t len = std::strlen(str);
        if (len < 2 || str[len - 1] != '%') {
            return false;
        }

        char *end = nullptr;
        errno = 0;
        const long pct = std::strtol(str, &end, 10);
        if (errno == ERANGE || end != str + len - 1 || pct < -LV_PCT_POS_MAX || pct > LV_PCT_POS_MAX) {
            return false;
        }

        out_coord = LV_PCT(static_cast<int32_t>(pct));
        return true;
    }

    return false;
}

inline void write_coord_value(int32_t coord, JsonVariant output)
{
    if (LV_COORD_IS_PCT(coord)) {
        char buf[16];
        // Note: In ArduinoJson, passing a non-const char[] buffer copies the string
        // into the document; ensure the buffer stays in scope during output.set(buf).
        std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(LV_COORD_GET_PCT(coord)));
        output.set(buf);
        return;
    }

    if (coord == LV_SIZE_CONTENT) {
        output.set("content");
    } else {
        output.set(coord);
    }
}

}  // namespace detail

inline bool decode_pos_coord(lv_property_t &prop, JsonVariantConst input, const char * /*name*/)
{
    int32_t coord = 0;
    if (!detail::parse_numeric_or_pct_coord(input, coord)) {
        return false;
    }
    prop.num = coord;
    return true;
}

inline bool encode_pos_coord(const lv_property_t &prop, JsonVariant output, const char * /*name*/)
{
    detail::write_coord_value(prop.num, output);
    return true;
}

inline bool decode_size_coord(lv_property_t &prop, JsonVariantConst input, const char * /*name*/)
{
    if (input.is<const char *>()) {
        const char *str = input.as<const char *>();
        if (str != nullptr && std::strcmp(str, "content") == 0) {
            prop.num = LV_SIZE_CONTENT;
            return true;
        }
    }

    int32_t coord = 0;
    if (!detail::parse_numeric_or_pct_coord(input, coord)) {
        return false;
    }
    prop.num = coord;
    return true;
}

inline bool encode_size_coord(const lv_property_t &prop, JsonVariant output, const char * /*name*/)
{
    detail::write_coord_value(prop.num, output);
    return true;
}

inline const HaspProperties::Mapping property_handlers[] = {
    { LV_PROPERTY_OBJ_X, decode_pos_coord, encode_pos_coord },
    { LV_PROPERTY_OBJ_Y, decode_pos_coord, encode_pos_coord },
    { LV_PROPERTY_OBJ_W, decode_size_coord, encode_size_coord },
    { LV_PROPERTY_OBJ_H, decode_size_coord, encode_size_coord },
    { LV_PROPERTY_OBJ_CONTENT_WIDTH, decode_size_coord, encode_size_coord },
    { LV_PROPERTY_OBJ_CONTENT_HEIGHT, decode_size_coord, encode_size_coord },
};

inline const size_t property_handler_count = sizeof(property_handlers) / sizeof(property_handlers[0]);

}  // namespace HaspCoords