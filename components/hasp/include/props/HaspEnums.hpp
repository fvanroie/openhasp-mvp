// src/props/HaspEnums.hpp
#pragma once

#include "HaspPropertiesTypes.hpp"

#if LV_USE_OBJ_PROPERTY

namespace HaspEnums {

/**
 * @brief Maps an integer enum value to a string label (canonical name or alias).
 */
struct Entry
{
    int32_t value;
    const char *label;
};

/**
 * @brief Searches a flat enum @c Entry list for a matching string label and returns its integer value.
 *
 * @param[in]  label     Input string label to match (case-sensitive).
 * @param[in]  entries   Pointer to the first @c Entry in the list.
 * @param[in]  count     Number of entries in @p entries.
 * @param[out] out_value Set to the matched enum integer value on success.
 * @return true if @p label matched an entry and @p out_value was set; false otherwise.
 */
inline bool parse_label(const char *label, const Entry *entries, size_t count, int32_t &out_value)
{
    if (label == nullptr || entries == nullptr) {
        return false;
    }

    for (size_t i = 0; i < count; ++i) {
        if (entries[i].label != nullptr && strcmp(label, entries[i].label) == 0) {
            out_value = entries[i].value;
            return true;
        }
    }
    return false;
}

/**
 * @brief Searches a flat enum @c Entry list for a matching integer value and returns its first label.
 *
 * @param[in]  value     Integer enum value to look up.
 * @param[in]  entries   Pointer to the first @c Entry in the list.
 * @param[in]  count     Number of entries in @p entries.
 * @param[out] out_label Set to the matching string label on success.
 * @return true if @p value matched an entry and @p out_label was set; false otherwise.
 */
inline bool format_value(int32_t value, const Entry *entries, size_t count, const char *&out_label)
{
    if (entries == nullptr) {
        return false;
    }

    for (size_t i = 0; i < count; ++i) {
        if (entries[i].value == value && entries[i].label != nullptr) {
            out_label = entries[i].label;
            return true;
        }
    }
    return false;
}

/**
 * @brief Parses a JSON string value into @p prop.num using a flat enum @c Entry list.
 *
 * @param[in,out] prop    Target LVGL property; sets @c prop.num on success.
 * @param[in]     input   Read-only ArduinoJson variant expected to hold a string label.
 * @param[in]     entries Pointer to the first @c Entry in the enum list.
 * @param[in]     count   Number of entries in @p entries.
 * @return true if @p input is a string matching an entry and @c prop.num was set; false otherwise.
 */
inline bool parse_entry_list(lv_property_t &prop, JsonVariantConst input, const Entry *entries, size_t count)
{
    if (!input.is<const char *>()) {
        return false;
    }

    int32_t parsed = 0;
    if (!parse_label(input.as<const char *>(), entries, count, parsed)) {
        return false;
    }

    prop.num = parsed;
    return true;
}

/**
 * @brief Formats @p prop.num into @p output as a string label using a flat enum @c Entry list.
 *
 * @param[in]     prop    Source LVGL property reading @c prop.num.
 * @param[in,out] output  ArduinoJson variant slot set to the matched string label on success.
 * @param[in]     entries Pointer to the first @c Entry in the enum list.
 * @param[in]     count   Number of entries in @p entries.
 * @return true if @c prop.num matched an entry and @p output was set; false otherwise.
 */
inline bool format_entry_list(const lv_property_t &prop, JsonVariant output, const Entry *entries, size_t count)
{
    const char *label = nullptr;
    if (!format_value(static_cast<int32_t>(prop.num), entries, count, label)) {
        return false;
    }

    output.set(label);
    return true;
}

#define HASP_ENUM_HANDLERS(name)                                                                              \
    inline bool parse_##name(lv_property_t &prop, JsonVariantConst input, const char * /*name*/)              \
    {                                                                                                         \
        return parse_entry_list(prop, input, array_##name, sizeof(array_##name) / sizeof(array_##name[0]));   \
    }                                                                                                         \
    inline bool format_##name(const lv_property_t &prop, JsonVariant output, const char * /*name*/)           \
    {                                                                                                         \
        return format_entry_list(prop, output, array_##name, sizeof(array_##name) / sizeof(array_##name[0])); \
    }

// ==========================================
// CATEGORY 1: GENERAL OBJECT & STYLE ENUMS
// ==========================================

inline constexpr Entry array_align[] = {
    { LV_ALIGN_DEFAULT, "default" },
    { LV_ALIGN_CENTER, "center" },
    { LV_ALIGN_TOP_LEFT, "top_left" },
    { LV_ALIGN_TOP_MID, "top_mid" },
    { LV_ALIGN_TOP_RIGHT, "top_right" },
    { LV_ALIGN_BOTTOM_LEFT, "bottom_left" },
    { LV_ALIGN_BOTTOM_MID, "bottom_mid" },
    { LV_ALIGN_BOTTOM_RIGHT, "bottom_right" },
    { LV_ALIGN_LEFT_MID, "left_mid" },
    { LV_ALIGN_RIGHT_MID, "right_mid" },
    { LV_ALIGN_BOTTOM_LEFT, "btm_left" },
    { LV_ALIGN_BOTTOM_MID, "btm_mid" },
    { LV_ALIGN_BOTTOM_RIGHT, "btm_right" },
};
HASP_ENUM_HANDLERS(align)

inline constexpr Entry array_blur_quality[] = {
    { LV_BLUR_QUALITY_AUTO, "auto" },
    { LV_BLUR_QUALITY_SPEED, "speed" },
    { LV_BLUR_QUALITY_PRECISION, "precision" },
};
HASP_ENUM_HANDLERS(blur_quality)

inline constexpr Entry array_base_dir[] = {
    { LV_BASE_DIR_LTR, "ltr" },
    { LV_BASE_DIR_RTL, "rtl" },
    { LV_BASE_DIR_AUTO, "auto" },
    { LV_BASE_DIR_NEUTRAL, "neutral" },
    { LV_BASE_DIR_WEAK, "weak" },
};
HASP_ENUM_HANDLERS(base_dir)

inline constexpr Entry array_dir[] = {
    { LV_DIR_NONE, "none" },
    { LV_DIR_LEFT, "left" },
    { LV_DIR_RIGHT, "right" },
    { LV_DIR_TOP, "top" },
    { LV_DIR_BOTTOM, "bottom" },
    { LV_DIR_HOR, "horizontal" },
    { LV_DIR_VER, "vertical" },
    { LV_DIR_ALL, "all" },
    { LV_DIR_BOTTOM, "btm" },
    { LV_DIR_HOR, "hor" },
    { LV_DIR_VER, "ver" },
};
HASP_ENUM_HANDLERS(dir)

inline constexpr Entry array_scrollbar_mode[] = {
    { LV_SCROLLBAR_MODE_OFF, "off" },
    { LV_SCROLLBAR_MODE_ON, "on" },
    { LV_SCROLLBAR_MODE_AUTO, "auto" },
    { LV_SCROLLBAR_MODE_ACTIVE, "active" },
    { LV_SCROLLBAR_MODE_ACTIVE, "act" },
};
HASP_ENUM_HANDLERS(scrollbar_mode)

inline constexpr Entry array_scroll_snap[] = {
    { LV_SCROLL_SNAP_NONE, "none" },
    { LV_SCROLL_SNAP_START, "start" },
    { LV_SCROLL_SNAP_CENTER, "center" },
    { LV_SCROLL_SNAP_END, "end" },
};
HASP_ENUM_HANDLERS(scroll_snap)

inline constexpr Entry array_text_align[] = {
    { LV_TEXT_ALIGN_LEFT, "left" },
    { LV_TEXT_ALIGN_CENTER, "center" },
    { LV_TEXT_ALIGN_RIGHT, "right" },
    { LV_TEXT_ALIGN_AUTO, "auto" },
};
HASP_ENUM_HANDLERS(text_align)

inline constexpr Entry array_text_decor[] = {
    { LV_TEXT_DECOR_NONE, "none" },
    { LV_TEXT_DECOR_UNDERLINE, "underline" },
    { LV_TEXT_DECOR_STRIKETHROUGH, "strikethrough" },
    { LV_TEXT_DECOR_UNDERLINE, "under" },
    { LV_TEXT_DECOR_STRIKETHROUGH, "strike" },
};
HASP_ENUM_HANDLERS(text_decor)

inline constexpr Entry array_blend_mode[] = {
    { LV_BLEND_MODE_NORMAL, "normal" },
    { LV_BLEND_MODE_ADDITIVE, "additive" },
    { LV_BLEND_MODE_SUBTRACTIVE, "subtractive" },
    { LV_BLEND_MODE_MULTIPLY, "multiply" },
    { LV_BLEND_MODE_ADDITIVE, "add" },
    { LV_BLEND_MODE_SUBTRACTIVE, "sub" },
    { LV_BLEND_MODE_MULTIPLY, "mul" },
};
HASP_ENUM_HANDLERS(blend_mode)

inline constexpr Entry array_border_side[] = {
    { LV_BORDER_SIDE_NONE, "none" },
    { LV_BORDER_SIDE_TOP, "top" },
    { LV_BORDER_SIDE_BOTTOM, "bottom" },
    { LV_BORDER_SIDE_LEFT, "left" },
    { LV_BORDER_SIDE_RIGHT, "right" },
    { LV_BORDER_SIDE_INTERNAL, "internal" },
    { LV_BORDER_SIDE_BOTTOM, "btm" },
    { LV_BORDER_SIDE_INTERNAL, "int" },
};
HASP_ENUM_HANDLERS(border_side)

// ==========================================
// CATEGORY 2: FLEX & GRID LAYOUT ENUMS
// ==========================================

inline constexpr Entry array_flex_flow[] = {
    { LV_FLEX_FLOW_ROW, "row" },
    { LV_FLEX_FLOW_COLUMN, "column" },
    { LV_FLEX_FLOW_ROW_WRAP, "row_wrap" },
    { LV_FLEX_FLOW_ROW_REVERSE, "row_reverse" },
    { LV_FLEX_FLOW_ROW_WRAP_REVERSE, "row_wrap_reverse" },
    { LV_FLEX_FLOW_COLUMN_WRAP, "column_wrap" },
    { LV_FLEX_FLOW_COLUMN_REVERSE, "column_reverse" },
    { LV_FLEX_FLOW_COLUMN_WRAP_REVERSE, "column_wrap_reverse" },
    { LV_FLEX_FLOW_ROW_REVERSE, "row_rev" },
    { LV_FLEX_FLOW_ROW_WRAP_REVERSE, "row_wrap_rev" },
    { LV_FLEX_FLOW_COLUMN_WRAP, "col_wrap" },
    { LV_FLEX_FLOW_COLUMN_REVERSE, "col_rev" },
    { LV_FLEX_FLOW_COLUMN_WRAP_REVERSE, "col_wrap_rev" },
};
HASP_ENUM_HANDLERS(flex_flow)

inline constexpr Entry array_flex_align[] = {
    { LV_FLEX_ALIGN_START, "start" },
    { LV_FLEX_ALIGN_CENTER, "center" },
    { LV_FLEX_ALIGN_END, "end" },
    { LV_FLEX_ALIGN_SPACE_EVENLY, "space_evenly" },
    { LV_FLEX_ALIGN_SPACE_BETWEEN, "space_between" },
    { LV_FLEX_ALIGN_SPACE_AROUND, "space_around" },
    { LV_FLEX_ALIGN_SPACE_EVENLY, "evenly" },
    { LV_FLEX_ALIGN_SPACE_BETWEEN, "between" },
    { LV_FLEX_ALIGN_SPACE_AROUND, "around" },
};
HASP_ENUM_HANDLERS(flex_align)

inline constexpr Entry array_grid_align[] = {
    { LV_GRID_ALIGN_START, "start" },
    { LV_GRID_ALIGN_CENTER, "center" },
    { LV_GRID_ALIGN_END, "end" },
    { LV_GRID_ALIGN_STRETCH, "stretch" },
    { LV_GRID_ALIGN_SPACE_EVENLY, "space_evenly" },
    { LV_GRID_ALIGN_SPACE_BETWEEN, "space_between" },
    { LV_GRID_ALIGN_SPACE_AROUND, "space_around" },
    { LV_GRID_ALIGN_SPACE_EVENLY, "evenly" },
    { LV_GRID_ALIGN_SPACE_BETWEEN, "between" },
    { LV_GRID_ALIGN_SPACE_AROUND, "around" },
};
HASP_ENUM_HANDLERS(grid_align)

// ==========================================
// CATEGORY 3: WIDGET SPECIFIC ENUMS
// ==========================================

inline constexpr Entry array_label_long_mode[] = {
    { LV_LABEL_LONG_MODE_WRAP, "wrap" },
    { LV_LABEL_LONG_MODE_DOTS, "dots" },
    { LV_LABEL_LONG_MODE_SCROLL, "scroll" },
    { LV_LABEL_LONG_MODE_SCROLL_CIRCULAR, "circular" },
    { LV_LABEL_LONG_MODE_CLIP, "clip" },
    { LV_LABEL_LONG_MODE_SCROLL_CIRCULAR, "circ" },
};
HASP_ENUM_HANDLERS(label_long_mode)

inline constexpr Entry array_bar_mode[] = {
    { LV_BAR_MODE_NORMAL, "normal" },
    { LV_BAR_MODE_SYMMETRICAL, "symmetrical" },
    { LV_BAR_MODE_RANGE, "range" },
    { LV_BAR_MODE_SYMMETRICAL, "sym" },
};
HASP_ENUM_HANDLERS(bar_mode)

inline constexpr Entry array_slider_orientation[] = {
    { LV_SLIDER_ORIENTATION_AUTO, "auto" },
    { LV_SLIDER_ORIENTATION_HORIZONTAL, "horizontal" },
    { LV_SLIDER_ORIENTATION_VERTICAL, "vertical" },
    { LV_SLIDER_ORIENTATION_HORIZONTAL, "hor" },
    { LV_SLIDER_ORIENTATION_VERTICAL, "ver" },
};
HASP_ENUM_HANDLERS(slider_orientation)

inline constexpr Entry array_image_align[] = {
    { LV_IMAGE_ALIGN_DEFAULT, "default" },
    { LV_IMAGE_ALIGN_CENTER, "center" },
    { LV_IMAGE_ALIGN_TILE, "tile" },
};
HASP_ENUM_HANDLERS(image_align)

inline constexpr Entry array_arc_mode[] = {
    { LV_ARC_MODE_NORMAL, "normal" },
    { LV_ARC_MODE_SYMMETRICAL, "symmetrical" },
    { LV_ARC_MODE_REVERSE, "reverse" },
    { LV_ARC_MODE_SYMMETRICAL, "sym" },
    { LV_ARC_MODE_REVERSE, "rev" },
};
HASP_ENUM_HANDLERS(arc_mode)

#undef HASP_ENUM_HANDLERS

inline const HaspProperties::Mapping property_handlers[] = {
    { LV_PROPERTY_ARC_MODE, parse_arc_mode, format_arc_mode },
    { LV_PROPERTY_BAR_MODE, parse_bar_mode, format_bar_mode },
    { LV_PROPERTY_DROPDOWN_DIR, parse_dir, format_dir },
    { LV_PROPERTY_IMAGE_INNER_ALIGN, parse_image_align, format_image_align },
    { LV_PROPERTY_IMAGE_BLEND_MODE, parse_blend_mode, format_blend_mode },
    { LV_PROPERTY_LABEL_LONG_MODE, parse_label_long_mode, format_label_long_mode },
    { LV_PROPERTY_OBJ_ALIGN, parse_align, format_align },
    { LV_PROPERTY_OBJ_SCROLLBAR_MODE, parse_scrollbar_mode, format_scrollbar_mode },
    { LV_PROPERTY_OBJ_SCROLL_DIR, parse_dir, format_dir },
    { LV_PROPERTY_OBJ_SCROLL_SNAP_X, parse_scroll_snap, format_scroll_snap },
    { LV_PROPERTY_OBJ_SCROLL_SNAP_Y, parse_scroll_snap, format_scroll_snap },
    { LV_PROPERTY_SPINBOX_DIGIT_STEP_DIRECTION, parse_dir, format_dir },
    { LV_PROPERTY_TABVIEW_TAB_BAR_POSITION, parse_dir, format_dir },
    { LV_PROPERTY_STYLE_ALIGN, parse_align, format_align },
    { LV_PROPERTY_STYLE_TEXT_ALIGN, parse_text_align, format_text_align },
    { LV_PROPERTY_STYLE_TEXT_DECOR, parse_text_decor, format_text_decor },
    { LV_PROPERTY_STYLE_BASE_DIR, parse_base_dir, format_base_dir },
    { LV_PROPERTY_STYLE_BLEND_MODE, parse_blend_mode, format_blend_mode },
    { LV_PROPERTY_STYLE_BLUR_QUALITY, parse_blur_quality, format_blur_quality },
    { LV_PROPERTY_STYLE_DROP_SHADOW_QUALITY, parse_blur_quality, format_blur_quality },
    { LV_PROPERTY_STYLE_BORDER_SIDE, parse_border_side, format_border_side },
    { LV_PROPERTY_STYLE_FLEX_FLOW, parse_flex_flow, format_flex_flow },
    { LV_PROPERTY_STYLE_FLEX_MAIN_PLACE, parse_flex_align, format_flex_align },
    { LV_PROPERTY_STYLE_FLEX_CROSS_PLACE, parse_flex_align, format_flex_align },
    { LV_PROPERTY_STYLE_FLEX_TRACK_PLACE, parse_flex_align, format_flex_align },
    { LV_PROPERTY_STYLE_GRID_COLUMN_ALIGN, parse_grid_align, format_grid_align },
    { LV_PROPERTY_STYLE_GRID_ROW_ALIGN, parse_grid_align, format_grid_align },
    { LV_PROPERTY_STYLE_GRID_CELL_X_ALIGN, parse_grid_align, format_grid_align },
    { LV_PROPERTY_STYLE_GRID_CELL_Y_ALIGN, parse_grid_align, format_grid_align },
};

inline constexpr size_t property_handler_count = sizeof(property_handlers) / sizeof(property_handlers[0]);

/**
 * @brief Parses a JSON enum property into @p prop.num by scanning @c property_handlers.
 *
 * @param[in,out] prop  Target LVGL property; sets @c prop.num on match.
 * @param[in]     input Read-only ArduinoJson variant holding the enum string.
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
 * @brief Formats @p prop.num into @p output as an enum string by scanning @c property_handlers.
 *
 * @param[in]     prop   Source LVGL property reading @c prop.id and @c prop.num.
 * @param[in,out] output ArduinoJson variant slot set to the matched enum string on success.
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

}  // namespace HaspEnums

#else
#pragma message("LV_USE_OBJ_PROPERTY is disabled, object properties cannot be set or queried by name")
#endif  // LV_USE_OBJ_PROPERTY