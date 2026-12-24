#pragma once

#include <ArduinoJson.h>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <lvgl.h>

namespace HaspProperties {
/**
 * @brief Function pointer type for parsing a JSON value into an LVGL property.
 *
 * @param[in,out] prop  Target LVGL property structure populated on success.
 * @param[in]     input Read-only ArduinoJson variant containing the source value.
 * @param[in]     name  Property name for diagnostics or context-aware error messages.
 * @return true if @p input was valid and @p prop was updated; false otherwise.
 */
using Parser = bool (*)(lv_property_t &prop, JsonVariantConst input, const char *name);

/**
 * @brief Function pointer type for formatting an LVGL property into a JSON value.
 *
 * @param[in]     prop   Source LVGL property structure to read from.
 * @param[in,out] output ArduinoJson variant slot populated with the formatted value.
 * @param[in]     name   Property name for diagnostics or context-aware formatting.
 * @return true if @p prop was formatted into @p output; false otherwise.
 */
using Formatter = bool (*)(const lv_property_t &prop, JsonVariant output, const char *name);

/**
 * @brief Bidirectional conversion entry binding a property ID to parse and format handlers.
 *
 * @var prop_id  LVGL property identifier matched against incoming/outgoing properties.
 * @var parse    Handler converting JSON input to @c lv_property_t (may be @c nullptr if unsupported).
 * @var format   Handler converting @c lv_property_t to JSON output (may be @c nullptr if unsupported).
 */
struct Mapping
{
    lv_prop_id_t prop_id;
    Parser parse;
    Formatter format;
};

/**
 * @brief Contiguous view of property mappings treated as a single lookup table.
 *
 * @var items Pointer to the first @c Mapping entry (may be @c nullptr if @c count is 0).
 * @var count Number of @c Mapping entries in @c items.
 */
struct Table
{
    const Mapping *items;
    size_t count;
};

}  // namespace HaspProperties