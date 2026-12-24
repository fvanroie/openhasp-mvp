// src/props/HaspCoordinates.hpp
#pragma once

#include "HaspPropertiesTypes.hpp"

#if LV_USE_OBJ_PROPERTY

namespace HaspCoordinates {

namespace detail {

/**
 * @brief Parses a numeric pixel coordinate or percentage string (e.g. "50%") into an LVGL coordinate.
 *
 * @param[in]  input     Read-only ArduinoJson variant holding an integer or percentage string.
 * @param[out] out_coord Encoded LVGL coordinate populated on success.
 * @return true if @p input is within bounds and converted into @p out_coord; false otherwise.
 */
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

/**
 * @brief Formats an LVGL coordinate value into @p output as percentage string, "content", or integer.
 *
 * @param[in]     coord  Encoded LVGL coordinate value.
 * @param[in,out] output ArduinoJson variant slot populated with the formatted value.
 */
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

/**
 * @brief Parses a positional coordinate (x or y) from JSON into @c prop.num.
 *
 * @param[in,out] prop  Target LVGL property; sets @c prop.num on success.
 * @param[in]     input Read-only ArduinoJson variant holding a coordinate value.
 * @param[in]     name  Property name for diagnostics.
 * @return true if parsed into @c prop.num; false otherwise.
 */
inline bool parse_position_coord(lv_property_t &prop, JsonVariantConst input, const char * /*name*/)
{
    int32_t coord = 0;
    if (!detail::parse_numeric_or_pct_coord(input, coord)) {
        return false;
    }
    prop.num = coord;
    return true;
}

/**
 * @brief Formats a positional coordinate from @c prop.num into @p output.
 *
 * @param[in]     prop   Source LVGL property reading @c prop.num.
 * @param[in,out] output ArduinoJson variant slot populated with the formatted coordinate.
 * @param[in]     name   Property name for diagnostics.
 * @return true once @p output is populated.
 */
inline bool format_position_coord(const lv_property_t &prop, JsonVariant output, const char * /*name*/)
{
    detail::write_coord_value(prop.num, output);
    return true;
}

/**
 * @brief Parses a size coordinate (width, height, or content size) from JSON into @c prop.num.
 *
 * Accepts "content" (`LV_SIZE_CONTENT`), a percentage string, or an integer coordinate.
 *
 * @param[in,out] prop  Target LVGL property; sets @c prop.num on success.
 * @param[in]     input Read-only ArduinoJson variant holding a size value.
 * @param[in]     name  Property name for diagnostics.
 * @return true if parsed into @c prop.num; false otherwise.
 */
inline bool parse_size_coord(lv_property_t &prop, JsonVariantConst input, const char * /*name*/)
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

/**
 * @brief Formats a size coordinate from @c prop.num into @p output.
 *
 * @param[in]     prop   Source LVGL property reading @c prop.num.
 * @param[in,out] output ArduinoJson variant slot populated with the formatted coordinate.
 * @param[in]     name   Property name for diagnostics.
 * @return true once @p output is populated.
 */
inline bool format_size_coord(const lv_property_t &prop, JsonVariant output, const char * /*name*/)
{
    detail::write_coord_value(prop.num, output);
    return true;
}

inline const HaspProperties::Mapping property_handlers[] = {
    { LV_PROPERTY_OBJ_X, parse_position_coord, format_position_coord },
    { LV_PROPERTY_OBJ_Y, parse_position_coord, format_position_coord },
    { LV_PROPERTY_OBJ_W, parse_size_coord, format_size_coord },
    { LV_PROPERTY_OBJ_H, parse_size_coord, format_size_coord },
    { LV_PROPERTY_OBJ_CONTENT_WIDTH, parse_size_coord, format_size_coord },
    { LV_PROPERTY_OBJ_CONTENT_HEIGHT, parse_size_coord, format_size_coord },
};

inline const size_t property_handler_count = sizeof(property_handlers) / sizeof(property_handlers[0]);

/**
 * @brief Parses a JSON coordinate property into @p prop.num by scanning @c property_handlers.
 *
 * @param[in,out] prop  Target LVGL property; sets @c prop.num on match.
 * @param[in]     input Read-only ArduinoJson variant holding the coordinate value.
 * @param[in]     name  Property name passed to the matched parser.
 * @return true if @p prop.id was found and parsed into @c prop.num; false otherwise.
 */
inline bool parse(lv_property_t &prop, JsonVariantConst input, const char *name)
{
    for (size_t i = 0; i < property_handler_count; ++i) {
        const HaspProperties::Mapping &item = property_handlers[i];
        if (prop.id == item.prop_id) {
            return (item.parse != nullptr) && item.parse(prop, input, name);
        }
    }
    return false;
}

/**
 * @brief Formats @p prop.num into @p output by scanning @c property_handlers.
 *
 * @param[in]     prop   Source LVGL property reading @c prop.id and @c prop.num.
 * @param[in,out] output ArduinoJson variant slot set to the formatted coordinate on success.
 * @param[in]     name   Property name passed to the matched formatter.
 * @return true if @p prop.id was found and formatted into @p output; false otherwise.
 */
inline bool format(const lv_property_t &prop, JsonVariant output, const char *name)
{
    for (size_t i = 0; i < property_handler_count; ++i) {
        const HaspProperties::Mapping &item = property_handlers[i];
        if (prop.id == item.prop_id) {
            return (item.format != nullptr) && item.format(prop, output, name);
        }
    }
    return false;
}

}  // namespace HaspCoordinates

#else
#pragma message("LV_USE_OBJ_PROPERTY is disabled, object properties cannot be set or queried by name")
#endif  // LV_USE_OBJ_PROPERTY