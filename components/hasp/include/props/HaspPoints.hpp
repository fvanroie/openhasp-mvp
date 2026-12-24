// src/props/HaspPoint.hpp (or inside HaspProperties / HaspCoordinates)
#pragma once

#include "HaspCoordinates.hpp"

#if LV_USE_OBJ_PROPERTY

namespace HaspPoints {

/**
 * @brief Parses a 2-element coordinate array [x, y] into an @c lv_point_t.
 *
 * Each element is parsed via @c HaspCoordinates::detail::parse_numeric_or_pct_coord so
 * integer pixel coordinates and percentage strings (e.g. "50%") are both supported.
 *
 * @param[in]  input    Read-only ArduinoJson variant expected to be a 2-element array [x, y].
 * @param[out] out_pt   Target @c lv_point_t populated with @c x and @c y on success.
 * @return true if @p input is a valid 2-element coordinate array; false otherwise.
 */
inline bool parse_point_array(JsonVariantConst input, lv_point_t &out_pt)
{
    if (!input.is<JsonArrayConst>()) {
        return false;
    }

    const JsonArrayConst arr = input.as<JsonArrayConst>();
    if (arr.size() != 2) {
        return false;
    }

    int32_t x = 0;
    int32_t y = 0;
    if (!HaspCoordinates::detail::parse_numeric_or_pct_coord(arr[0], x) ||
        !HaspCoordinates::detail::parse_numeric_or_pct_coord(arr[1], y)) {
        return false;
    }

    out_pt.x = x;
    out_pt.y = y;
    return true;
}

/**
 * @brief Formats an @c lv_property_t point into a 2-element JSON array [x, y].
 *
 * @param[in]     prop   Source @c lv_property_t to serialize.
 * @param[in,out] output ArduinoJson variant slot populated with [x, y].
 * @return true once @p output is populated.
 */
inline bool format_point_array(const lv_property_t &prop, JsonVariant output, const char * /*name*/)
{
    JsonArray arr = output.to<JsonArray>();
    HaspCoordinates::detail::write_coord_value(prop.point.x, arr.add<JsonVariant>());
    HaspCoordinates::detail::write_coord_value(prop.point.y, arr.add<JsonVariant>());
    return true;
}

/**
 * @brief Parses a point property into @p prop.point, rejecting read-only @c LV_PROPERTY_OBJ_SCROLL_END.
 *
 * @param[in,out] prop  Target LVGL property; sets @c prop.point on success.
 * @param[in]     input Read-only ArduinoJson variant providing [x, y].
 * @param[in]     name  Property name for diagnostics.
 * @return true if writable and parsed; false otherwise.
 */
inline bool parse(lv_property_t &prop, JsonVariantConst input, const char * /*name*/)
{
    if (prop.id == LV_PROPERTY_OBJ_SCROLL_END) {
        return false;
    }

    lv_point_t pt{};
    if (!parse_point_array(input, pt)) {
        return false;
    }

    prop.point = pt;
    return true;
}

/**
 * @brief Formats @p prop.point into @p output as a 2-element array [x, y].
 *
 * @param[in]     prop   Source LVGL property reading @c prop.point.
 * @param[in,out] output ArduinoJson variant slot populated with [x, y].
 * @param[in]     name   Property name for diagnostics.
 * @return true if formatted; false for unsupported point properties.
 */
inline bool format(const lv_property_t &prop, JsonVariant output, const char *name)
{
    if (prop.id != LV_PROPERTY_IMAGE_PIVOT && prop.id != LV_PROPERTY_OBJ_SCROLL_END) {
        return false;
    }

    return format_point_array(prop, output, name);
}

}  // namespace HaspPoints

#endif  // LV_USE_OBJ_PROPERTY