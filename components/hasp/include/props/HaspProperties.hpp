// src/props/HaspProperties.hpp
#pragma once

#if LV_USE_OBJ_PROPERTY

#include "HaspColors.hpp"
#include "HaspCoordinates.hpp"
#include "HaspDualProperties.hpp"
#include "HaspEnums.hpp"
#include "HaspPoints.hpp"
#include "HaspPropertiesTypes.hpp"

#ifndef HASP_PROPERTY_ID_TYPE
#define HASP_PROPERTY_ID_TYPE(id) (LV_PROPERTY_ID_TYPE(id) & 0x0F)
#endif

#ifndef HASP_PROPERTY_ID_TYPE2
#define HASP_PROPERTY_ID_TYPE2(id) (((id) >> LV_PROPERTY_TYPE2_SHIFT) & 0x0F)
#endif

#ifndef HASP_PROPERTY_ID_INDEX
#define HASP_PROPERTY_ID_INDEX(id) ((id) & 0x00FFFFFF)
#endif

namespace HaspProperties {

/**
 * @brief Parses a JSON color value into @p prop using @c HaspColors.
 *
 * @param[in,out] prop  Target LVGL property populated on success.
 * @param[in]     input Read-only ArduinoJson variant representing a color.
 * @param[in]     name  Property name for diagnostics.
 * @return true if @p input was parsed into a valid color; false otherwise.
 */
inline bool parse_color_value(lv_property_t &prop, JsonVariantConst input, const char *name)
{
    return HaspColors::parse_color(prop, input, name);
}

/**
 * @brief Formats a color property from @p prop into @p output using @c HaspColors.
 *
 * @param[in]     prop   Source LVGL property holding the color value.
 * @param[in,out] output ArduinoJson variant slot populated with the formatted color.
 * @param[in]     name   Property name for diagnostics.
 * @return true if @p prop was formatted into @p output; false otherwise.
 */
inline bool format_color_value(const lv_property_t &prop, JsonVariant output, const char *name)
{
    return HaspColors::format_color(prop, output, name);
}

namespace {

/**
 * @brief Parses a truthy or falsy string token into @p out_val.
 *
 * Accepts case-insensitive "true"/"on"/"yes"/"1" as @c true and
 * "false"/"off"/"no"/"0" as @c false.
 *
 * @param[in]  str     Null-terminated string to evaluate.
 * @param[out] out_val Populated with the parsed boolean when matched.
 * @return true if @p str matched a known boolean token; false otherwise.
 */
inline bool parse_bool_str(const char *str, bool &out_val)
{
    if (!str || !*str) {
        return false;
    }

    if (strcasecmp(str, "true") == 0 || strcasecmp(str, "on") == 0 || strcasecmp(str, "yes") == 0 ||
        strcmp(str, "1") == 0) {
        out_val = true;
        return true;
    }

    if (strcasecmp(str, "false") == 0 || strcasecmp(str, "off") == 0 || strcasecmp(str, "no") == 0 ||
        strcmp(str, "0") == 0) {
        out_val = false;
        return true;
    }

    return false;
}

}  // namespace

/**
 * @brief Parses a boolean, integer, or boolean string value into @c prop.enable.
 *
 * @param[in,out] prop  Target LVGL property; sets @c prop.enable on success.
 * @param[in]     input Read-only ArduinoJson variant providing a bool, int, or string.
 * @param[in]     name  Property name for diagnostics.
 * @return true if @p input was recognized as a boolean value; false otherwise.
 */
inline bool parse_boolean_value(lv_property_t &prop, JsonVariantConst input, const char * /*name*/)
{
    if (input.is<bool>()) {
        prop.enable = input.as<bool>();
        return true;
    }

    if (input.is<int32_t>() || input.is<int64_t>()) {
        prop.enable = (input.as<int64_t>() != 0);
        return true;
    }

    if (input.is<const char *>()) {
        bool val = false;
        if (parse_bool_str(input.as<const char *>(), val)) {
            prop.enable = val;
            return true;
        }
        return false;
    }

    return false;
}

/**
 * @brief Formats a boolean property from @p prop into @p output.
 *
 * @param[in]     prop   Source LVGL property reading @c prop.enable.
 * @param[in,out] output ArduinoJson variant slot populated with the boolean value.
 * @param[in]     name   Property name for diagnostics.
 * @return true once @p output is set.
 */
inline bool format_boolean_value(const lv_property_t &prop, JsonVariant output, const char * /*name*/)
{
    output.set(prop.enable != 0);
    return true;
}

/**
 * @brief Parses an integer property (coordinate, enum, or raw integer) into @p prop.num.
 *
 * @param[in,out] prop  Target LVGL property; sets @c prop.num on success.
 * @param[in]     input Read-only ArduinoJson variant supplying an integer, coordinate, or enum string.
 * @param[in]     name  Property name for diagnostics.
 * @return true if @p input was parsed into @c prop.num; false otherwise.
 */
inline bool parse_int_value(lv_property_t &prop, JsonVariantConst input, const char *name)
{
    if (HaspCoordinates::parse(prop, input, name)) {
        return true;
    }
    if (HaspEnums::parse(prop, input, name)) {
        return true;
    }
    if (!input.is<int32_t>()) {
        return false;
    }
    prop.num = input.as<int32_t>();
    return true;
}

/**
 * @brief Formats an integer property (coordinate, enum, or raw integer) from @p prop into @p output.
 *
 * @param[in]     prop   Source LVGL property reading @c prop.num.
 * @param[in,out] output ArduinoJson variant slot populated with the formatted value.
 * @param[in]     name   Property name for diagnostics.
 * @return true once @p output is populated.
 */
inline bool format_int_value(const lv_property_t &prop, JsonVariant output, const char *name)
{
    if (HaspCoordinates::format(prop, output, name)) {
        return true;
    }
    if (HaspEnums::format(prop, output, name)) {
        return true;
    }
    output.set(static_cast<int32_t>(prop.num));
    return true;
}

/**
 * @brief Parses a JSON string into @p prop as a text pointer.
 *
 * @note Ensure the backing string buffer stays valid for the lifetime of the LVGL property operation.
 *
 * @param[in,out] prop  Target LVGL property; sets @c prop.ptr on success.
 * @param[in]     input Read-only ArduinoJson variant expected to hold a string.
 * @param[in]     name  Property name for diagnostics.
 * @return true if @p input is a non-null string; false otherwise.
 */
inline bool parse_text_value(lv_property_t &prop, JsonVariantConst input, const char * /*name*/)
{
    if (!input.is<const char *>()) {
        return false;
    }
    const char *str = input.as<const char *>();
    if (str == nullptr) {
        return false;
    }
    prop.ptr = const_cast<char *>(str);
    return true;
}

/**
 * @brief Formats a text property from @p prop into @p output.
 *
 * @param[in]     prop   Source LVGL property reading @c prop.ptr.
 * @param[in,out] output ArduinoJson variant slot set to the string value on success.
 * @param[in]     name   Property name for diagnostics.
 * @return true if @p prop.ptr is non-null; false otherwise.
 */
inline bool format_text_value(const lv_property_t &prop, JsonVariant output, const char * /*name*/)
{
    const char *str = static_cast<const char *>(prop.ptr);
    if (str == nullptr) {
        return false;
    }
    output.set(str);
    return true;
}

/**
 * @brief Parses a JSON point value into @p prop using @c HaspPoints.
 *
 * @param[in,out] prop  Target LVGL property populated on success.
 * @param[in]     input Read-only ArduinoJson variant representing a point value.
 * @param[in]     name  Property name for diagnostics.
 * @return true if @p input was parsed into a valid point; false otherwise.
 */
inline bool parse_point_value(lv_property_t &prop, JsonVariantConst input, const char *name)
{
    return HaspPoints::parse(prop, input, name);
}

/**
 * @brief Formats a point property from @p prop into @p output using @c HaspPoints.
 *
 * @param[in]     prop   Source LVGL property holding the point value.
 * @param[in,out] output ArduinoJson variant slot populated with the formatted point.
 * @param[in]     name   Property name for diagnostics.
 * @return true if @p prop was formatted into @p output; false otherwise.
 */
inline bool format_point_value(const lv_property_t &prop, JsonVariant output, const char *name)
{
    return HaspPoints::format(prop, output, name);
}

/**
 * @brief Parses a numeric JSON value (floating-point or integer) into @c prop.precise.
 *
 * @param[in,out] prop  Target LVGL property; sets @c prop.precise on success.
 * @param[in]     input Read-only ArduinoJson variant providing a float, double, or integer.
 * @param[in]     name  Property name for diagnostics.
 * @return true if @p input is numeric (and not a boolean); false otherwise.
 */
inline bool parse_precise_value(lv_property_t &prop, JsonVariantConst input, const char * /*name*/)
{
    if (input.is<bool>()) {
        return false;
    }
    if (input.is<float>() || input.is<double>() || input.is<int32_t>() || input.is<int64_t>()) {
        prop.precise = input.as<float>();
        return true;
    }
    return false;
}

/**
 * @brief Formats @c prop.precise into @p output.
 *
 * @param[in]     prop   Source LVGL property reading @c prop.precise.
 * @param[in,out] output ArduinoJson variant slot set to @c prop.precise.
 * @param[in]     name   Property name for diagnostics.
 * @return true once @p output is populated.
 */
inline bool format_precise_value(const lv_property_t &prop, JsonVariant output, const char * /*name*/)
{
    output.set(prop.precise);
    return true;
}

/**
 * @brief Parses a JSON value into @p prop, dispatching two-argument (@c ID2) or single-argument types.
 *
 * @param[in,out] prop  Target LVGL property populated on success.
 * @param[in]     input Read-only ArduinoJson variant supplying the incoming value.
 * @param[in]     name  Property name for diagnostics.
 * @return true if parsing succeeded; false otherwise.
 */
inline bool parse(lv_property_t &prop, JsonVariantConst input, const char *name)
{
    if (HASP_PROPERTY_ID_TYPE2(prop.id) != LV_PROPERTY_ID_INVALID) {
        return HaspDualProperties::parse(prop, input, name);
    }

    const lv_prop_id_t prop_type = static_cast<lv_prop_id_t>(HASP_PROPERTY_ID_TYPE(prop.id));

    switch (prop_type) {
        case LV_PROPERTY_TYPE_INT:
            return parse_int_value(prop, input, name);

        case LV_PROPERTY_TYPE_BOOL:
            return parse_boolean_value(prop, input, name);

        case LV_PROPERTY_TYPE_COLOR:
            return parse_color_value(prop, input, name);

        case LV_PROPERTY_TYPE_TEXT:
            return parse_text_value(prop, input, name);

        case LV_PROPERTY_TYPE_POINT:
            return parse_point_value(prop, input, name);

        case LV_PROPERTY_TYPE_PRECISE:
            return parse_precise_value(prop, input, name);

        default:
            return false;
    }
}

/**
 * @brief Formats @p prop into @p output, dispatching two-argument (@c ID2) or single-argument types.
 *
 * @param[in]     prop   Source LVGL property providing the current value.
 * @param[in,out] output ArduinoJson variant slot populated with the formatted value.
 * @param[in]     name   Property name for diagnostics.
 * @return true if formatting succeeded; false otherwise.
 */
inline bool format(const lv_property_t &prop, JsonVariant output, const char *name)
{
    if (HASP_PROPERTY_ID_TYPE2(prop.id) != LV_PROPERTY_ID_INVALID) {
        return HaspDualProperties::format(prop, output, name);
    }

    const lv_prop_id_t prop_type = static_cast<lv_prop_id_t>(HASP_PROPERTY_ID_TYPE(prop.id));

    switch (prop_type) {
        case LV_PROPERTY_TYPE_INT:
            return format_int_value(prop, output, name);

        case LV_PROPERTY_TYPE_BOOL:
            return format_boolean_value(prop, output, name);

        case LV_PROPERTY_TYPE_COLOR:
            return format_color_value(prop, output, name);

        case LV_PROPERTY_TYPE_TEXT:
            return format_text_value(prop, output, name);

        case LV_PROPERTY_TYPE_POINT:
            return format_point_value(prop, output, name);

        case LV_PROPERTY_TYPE_PRECISE:
            return format_precise_value(prop, output, name);

        default:
            return false;
    }
}

}  // namespace HaspProperties

#else
#pragma message("LV_USE_OBJ_PROPERTY is disabled, object properties cannot be set or queried by name")
#endif  // LV_USE_OBJ_PROPERTY