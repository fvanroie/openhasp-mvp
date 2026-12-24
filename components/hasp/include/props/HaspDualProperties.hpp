#pragma once

#include "HaspPropertiesTypes.hpp"

#if LV_USE_OBJ_PROPERTY

namespace HaspDualProperties {

/**
 * @brief Parses an integer value and optional animation flag from a scalar int or [int, bool/int] array.
 *
 * Accepts a single integer (setting @p prop.arg2.enable to @c false) or a 2-element @c JsonArray
 * where element 0 is an integer and element 1 is a boolean or integer animation flag.
 *
 * @param[in,out] prop  Target property (@c arg1.num = value, @c arg2.enable = animation flag).
 * @param[in]     input Read-only ArduinoJson variant providing an int or [int, anim] array.
 * @param[in]     name  Property name for diagnostics.
 * @return true if @p input matches a supported shape and types; false otherwise.
 */
inline bool parse_int_anim(lv_property_t &prop, JsonVariantConst input, const char * /*name*/)
{
    if (input.is<int32_t>()) {
        prop.arg1.num = input.as<int32_t>();
        prop.arg2.enable = false;
        return true;
    }

    if (!input.is<JsonArrayConst>()) {
        return false;
    }

    const JsonArrayConst arr = input.as<JsonArrayConst>();
    if (arr.size() != 2 || !arr[0].is<int32_t>()) {
        return false;
    }

    bool anim = false;
    if (arr[1].is<bool>()) {
        anim = arr[1].as<bool>();
    } else if (arr[1].is<int32_t>()) {
        anim = (arr[1].as<int32_t>() != 0);
    } else {
        return false;
    }

    prop.arg1.num = arr[0].as<int32_t>();
    prop.arg2.enable = anim;
    return true;
}

/**
 * @brief Formats the primary integer value of an animated property into @p output.
 *
 * Writes @c prop.arg1.num as a scalar since animation state is not retained after completion.
 *
 * @param[in]     prop   Source property reading @c arg1.num.
 * @param[in,out] output ArduinoJson variant slot populated with @c prop.arg1.num.
 * @param[in]     name   Property name for diagnostics.
 * @return true once @p output is populated.
 */
inline bool format_int_anim(const lv_property_t &prop, JsonVariant output, const char * /*name*/)
{
    output.set(static_cast<int32_t>(prop.arg1.num));
    return true;
}

/**
 * @brief Parses a 2-element integer array [first, second] into @p prop.arg1.num and @p prop.arg2.num.
 *
 * @param[in,out] prop  Target property (@c arg1.num = first int, @c arg2.num = second int).
 * @param[in]     input Read-only ArduinoJson variant providing a 2-element integer array.
 * @param[in]     name  Property name for diagnostics.
 * @return true if @p input is a 2-element integer array with @c first <= @c second; false otherwise.
 */
inline bool parse_int_int(lv_property_t &prop, JsonVariantConst input, const char * /*name*/)
{
    if (!input.is<JsonArrayConst>()) {
        return false;
    }

    const JsonArrayConst arr = input.as<JsonArrayConst>();
    if (arr.size() != 2 || !arr[0].is<int32_t>() || !arr[1].is<int32_t>()) {
        return false;
    }

    const int32_t first = arr[0].as<int32_t>();
    const int32_t second = arr[1].as<int32_t>();
    if (first > second) {
        return false;
    }

    prop.arg1.num = first;
    prop.arg2.num = second;
    return true;
}

/**
 * @brief Formats two integer arguments (@c prop.arg1.num and @c prop.arg2.num) into a 2-element @c JsonArray.
 *
 * @param[in]     prop   Source property reading @c arg1.num and @c arg2.num.
 * @param[in,out] output ArduinoJson variant slot populated with [first, second].
 * @param[in]     name   Property name for diagnostics.
 * @return true if formatting succeeded.
 */
inline bool format_int_int(const lv_property_t &prop, JsonVariant output, const char * /*name*/)
{
    JsonArray arr = output.to<JsonArray>();
    arr.add(static_cast<int32_t>(prop.arg1.num));
    arr.add(static_cast<int32_t>(prop.arg2.num));
    return true;
}

/**
 * @brief Parses a roller mode name ("normal" or "infinite") into an @c lv_roller_mode_t enum value.
 *
 * @param[in]  mode_str Null-terminated mode name string.
 * @param[out] out_mode Parsed @c lv_roller_mode_t enum value on success.
 * @return true if @p mode_str matches a recognized roller mode; false otherwise.
 */
inline bool parse_roller_mode_str(const char *mode_str, lv_roller_mode_t &out_mode)
{
    if (mode_str == nullptr) {
        return false;
    }
    if (strcmp(mode_str, "normal") == 0) {
        out_mode = LV_ROLLER_MODE_NORMAL;
        return true;
    }
    if (strcmp(mode_str, "infinite") == 0) {
        out_mode = LV_ROLLER_MODE_INFINITE;
        return true;
    }
    return false;
}

/**
 * @brief Parses roller options text and mode from a string or [options, mode_str] array.
 *
 * Accepts a string scalar (defaulting @c arg2.num to @c LV_ROLLER_MODE_NORMAL) or a 2-element
 * array [options_str, mode_str] where @c mode_str is parsed into an @c lv_roller_mode_t enum.
 *
 * @note The underlying string pointer must remain valid for the lifetime of the LVGL setter call.
 *
 * @param[in,out] prop  Target roller options property (@c arg1.ptr = options string, @c arg2.num = mode).
 * @param[in]     input Read-only ArduinoJson variant providing a string or [string, mode_string].
 * @param[in]     name  Property name for diagnostics.
 * @return true if parsing succeeded; false otherwise.
 */
inline bool parse_roller_options(lv_property_t &prop, JsonVariantConst input, const char * /*name*/)
{
    if (input.is<const char *>()) {
        const char *str = input.as<const char *>();
        if (str == nullptr) {
            return false;
        }
        prop.arg1.ptr = const_cast<char *>(str);
        prop.arg2.num = LV_ROLLER_MODE_NORMAL;
        return true;
    }

    if (!input.is<JsonArrayConst>()) {
        return false;
    }

    const JsonArrayConst arr = input.as<JsonArrayConst>();
    if (arr.size() != 2 || !arr[0].is<const char *>() || !arr[1].is<const char *>()) {
        return false;
    }

    const char *str = arr[0].as<const char *>();
    if (str == nullptr) {
        return false;
    }

    lv_roller_mode_t mode = LV_ROLLER_MODE_NORMAL;
    if (!parse_roller_mode_str(arr[1].as<const char *>(), mode)) {
        return false;
    }

    prop.arg1.ptr = const_cast<char *>(str);
    prop.arg2.num = static_cast<int32_t>(mode);
    return true;
}

/**
 * @brief Frees a dynamically allocated array of @c const @c char* pointers and each string element.
 *
 * @param[in] ptr   Pointer to an array of @c count heap-allocated @c char* strings (may be @c nullptr).
 * @param[in] count Number of string slots in @p ptr.
 */
inline void free_string_array(const char **ptr, size_t count)
{
    if (ptr == nullptr) {
        return;
    }
    for (size_t i = 0; i < count; ++i) {
        lv_free(const_cast<char *>(ptr[i]));
    }
    lv_free(ptr);
}

/**
 * @brief Parses an array of string image sources into a newly allocated pointer array and strings.
 *
 * Allocates an array of @c count @c const @c char* entries and duplicates each string element into
 * its own allocation. Sets @c prop.arg1.ptr to the array and @c prop.arg2.num to @c count.
 * Retains no ownership after returning.
 *
 * @param[in,out] prop  Target animimage property (@c arg1.ptr = const char**, @c arg2.num = count).
 * @param[in]     input Read-only ArduinoJson variant providing a non-empty array of strings only.
 * @param[in]     name  Property name for diagnostics.
 * @return true if all items are non-null strings and allocations succeeded; false otherwise.
 */
inline bool parse_animimage_src_default(lv_property_t &prop, JsonVariantConst input, const char * /*name*/)
{
    if (!input.is<JsonArrayConst>()) {
        return false;
    }

    const JsonArrayConst arr = input.as<JsonArrayConst>();
    const size_t count = arr.size();
    if (count == 0) {
        return false;
    }

    for (size_t i = 0; i < count; ++i) {
        if (!arr[i].is<const char *>() || arr[i].as<const char *>() == nullptr) {
            return false;
        }
    }

    auto **list = static_cast<const char **>(lv_malloc(sizeof(const char *) * count));
    if (list == nullptr) {
        return false;
    }

    for (size_t i = 0; i < count; ++i) {
        list[i] = nullptr;
    }

    for (size_t i = 0; i < count; ++i) {
        const char *src = arr[i].as<const char *>();
        const size_t len = strlen(src) + 1;
        char *copy = static_cast<char *>(lv_malloc(len));
        if (copy == nullptr) {
            free_string_array(list, count);
            return false;
        }
        memcpy(copy, src, len);
        list[i] = copy;
    }

    prop.arg1.ptr = list;
    prop.arg2.num = static_cast<int32_t>(count);
    return true;
}

/**
 * @brief Mapping table for two-argument (@c ID2) properties across widgets.
 */
inline const HaspProperties::Mapping property_handlers[] = {
    { LV_PROPERTY_SLIDER_VALUE, parse_int_anim, format_int_anim },
    { LV_PROPERTY_SLIDER_LEFT_VALUE, parse_int_anim, format_int_anim },
    { LV_PROPERTY_SLIDER_RANGE, parse_int_int, format_int_int },
    { LV_PROPERTY_ROLLER_SELECTED, parse_int_anim, format_int_anim },
    { LV_PROPERTY_ROLLER_OPTIONS, parse_roller_options, nullptr },
    { LV_PROPERTY_ANIMIMAGE_SRC, parse_animimage_src_default, nullptr },
};

/**
 * @brief Number of entries in @c property_handlers.
 */
inline const size_t property_handler_count = sizeof(property_handlers) / sizeof(property_handlers[0]);

/**
 * @brief Parses a JSON dual-argument property into @p prop by scanning @c property_handlers.
 *
 * @param[in,out] prop  Target LVGL property updated by the matched parser.
 * @param[in]     input Read-only ArduinoJson variant providing the property input.
 * @param[in]     name  Property name passed to the matched parser.
 * @return true if @p prop.id was found and parsed; false otherwise.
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
 * @brief Formats @p prop into @p output by scanning @c property_handlers.
 *
 * @param[in]     prop   Source LVGL property read by the matched formatter.
 * @param[in,out] output ArduinoJson variant slot populated with the formatted value.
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

}  // namespace HaspDualProperties

#else
#pragma message("LV_USE_OBJ_PROPERTY is disabled, object properties cannot be set or queried by name")
#endif  // LV_USE_OBJ_PROPERTY