#pragma once
#include "lvgl.h"
#include <ArduinoJson.h>
#include <cstddef>
#include <cstdint>

#include "props/HaspProperties.hpp"

#if LV_USE_OBJ_PROPERTY
#else
#pragma message("LV_USE_OBJ_PROPERTY is disabled, object properties cannot be set or queried by name")
#endif

namespace HaspEnums {

/**
 * @brief Maps a single enum/integer constant to a string label (canonical or shorthand).
 *
 * Entries are stored in Flash (.rodata). For encoding, the first entry matching
 * `value` is treated as the canonical string, so list canonical names first.
 */
struct Mapping
{
    int32_t value;
    const char *name;
};

using PropertyHandler = bool (*)(lv_property_t &prop, JsonVariantConst value, const char *prop_name);

// Non-template code implementations (defined in HaspEnum.cpp)

/**
 * @brief Decodes a string label into its integer enum value using a mapping table.
 *
 * Performs a case-insensitive comparison against `entries[0..count-1]`. When a
 * match is found, writes the mapped value to `out_value` and returns true. If
 * `input` or `entries` is null or no entry matches, returns false and leaves
 * `out_value` untouched.
 *
 * @param input     Null-terminated label string to decode.
 * @param table     Pointer to the first element of the mapping array.
 * @param count     Number of elements in the mapping array.
 * @param out_value Output reference receiving the decoded `int32_t` enum value on match.
 * @return true if a matching label was found, false otherwise.
 */
bool decode(const char *input, const Mapping *table, size_t count, int32_t &out_value);

/**
 * @brief Encodes an integer enum value into its first (canonical) string label.
 *
 * Scans `entries[0..count-1]` and sets `out_name` to the first entry whose
 * `value` matches. Because canonical entries are listed first in each table,
 * encoding always produces the canonical label. Leaves `out_name` untouched if
 * `value` is not found.
 *
 * @param value    Integer enum value to encode.
 * @param table    Pointer to the first element of the mapping array.
 * @param count    Number of elements in the mapping array.
 * @param out_name Output reference receiving the canonical string pointer on match.
 * @return true if `value` was found in the table, false otherwise.
 */
bool encode(int32_t value, const Mapping *table, size_t count, const char *&out_name);

/**
 * @brief Populates an `lv_property_t` from a string value using a given enum table.
 *
 * Decodes `str` via `table`. On success, sets `prop.id = prop_id` and stores the
 * decoded enum in `prop.num`, returning true. On invalid input, leaves `prop`
 * untouched and returns false.
 *
 * @param prop     Target `lv_property_t` to populate on success.
 * @param prop_id  LVGL property ID to assign to `prop.id`.
 * @param str      Input string value to decode.
 * @param table    Enum mapping table for this property.
 * @param count    Number of elements in the mapping array.
 * @return true if decoded and applied, false if `str` is invalid or not found.
 */
bool apply_property(lv_property_t &prop, uint32_t prop_id, const char *str, const Mapping *table, size_t count);

/**
 * @brief Serializes an enum-backed `lv_property_t` to its canonical string label.
 *
 * Looks up `prop.num` in `table` and sets `out_str` to the canonical string
 * pointer in Flash (.rodata). Returns false if `prop.num` has no matching entry.
 *
 * @param prop     Source `lv_property_t` holding the enum in `prop.num`.
 * @param table    Enum mapping table for this property.
 * @param count    Number of elements in the mapping array.
 * @param out_str  Output reference receiving the canonical string pointer on success.
 * @return true if serialized, false if `prop.num` is not found in `table`.
 */
bool serialize_property(const lv_property_t &prop, const Mapping *table, size_t count, const char *&out_str);

void log_allowed_values(const char *input, const Mapping *table, size_t count, bool include_aliases = false);

bool decode_enum(lv_property_t &prop,
    JsonVariantConst value,
    const char *prop_name,
    const char *enum_name,
    const Mapping *table,
    size_t count);

// ===========================================
// Template trampolines: Thin wrappers only!
// ===========================================
template <size_t N> bool decode(const char *input, const Mapping (&table)[N], int32_t &out_value)
{
    return decode(input, table, N, out_value);
}

template <size_t N> bool encode(int32_t value, const Mapping (&table)[N], const char *&out_name)
{
    return encode(value, table, N, out_name);
}

template <size_t N>
bool apply_property(lv_property_t &prop, uint32_t prop_id, const char *str, const Mapping (&table)[N])
{
    return apply_property(prop, prop_id, str, table, N);
}

template <size_t N> bool serialize_property(const lv_property_t &prop, const Mapping (&table)[N], const char *&out_str)
{
    return serialize_property(prop, table, N, out_str);
}

template <size_t N> void log_allowed_values(const char *input, const Mapping (&table)[N], bool include_aliases = false)
{
    log_allowed_values(input, table, N, include_aliases);
}

// ===========================================
// Handler generation macro: Thin wrapper only
// ===========================================

// Expands the macro to a small named handler wrapper function
#define HASP_ENUM_HANDLER(name, description)                                                      \
    inline bool decode_##name(lv_property_t &prop, JsonVariantConst value, const char *prop_name) \
    {                                                                                             \
        return decode_enum(prop,                                                                  \
            value,                                                                                \
            prop_name,                                                                            \
            description,                                                                          \
            array_##name,                                                                         \
            sizeof(array_##name) / sizeof(array_##name[0]));                                      \
    }

// ==========================================
// CATEGORY 1: GENERAL OBJECT & STYLE ENUMS
// ==========================================

// Base Object Alignment
inline constexpr HaspEnums::Mapping array_align[] = {
    // Canonical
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
    // Shorthand
    { LV_ALIGN_BOTTOM_LEFT, "btm_left" },
    { LV_ALIGN_BOTTOM_MID, "btm_mid" },
    { LV_ALIGN_BOTTOM_RIGHT, "btm_right" },
};
HASP_ENUM_HANDLER(align, "alignment")

inline constexpr HaspEnums::Mapping array_blur_quality[] = {
    // Canonical
    { LV_BLUR_QUALITY_AUTO, "auto" },
    { LV_BLUR_QUALITY_SPEED, "speed" },
    { LV_BLUR_QUALITY_PRECISION, "precision" },
};
HASP_ENUM_HANDLER(blur_quality, "blur quality")

inline constexpr HaspEnums::Mapping array_base_dir[] = {
    // Canonical
    { LV_BASE_DIR_LTR, "ltr" },
    { LV_BASE_DIR_RTL, "rtl" },
    { LV_BASE_DIR_AUTO, "auto" },
    { LV_BASE_DIR_NEUTRAL, "neutral" },
    { LV_BASE_DIR_WEAK, "weak" },
};
HASP_ENUM_HANDLER(base_dir, "base direction")

// Directions (Paddings, Layouts, etc.)
inline constexpr HaspEnums::Mapping array_dir[] = {
    // Canonical
    { LV_DIR_NONE, "none" },
    { LV_DIR_LEFT, "left" },
    { LV_DIR_RIGHT, "right" },
    { LV_DIR_TOP, "top" },
    { LV_DIR_BOTTOM, "bottom" },
    { LV_DIR_HOR, "horizontal" },
    { LV_DIR_VER, "vertical" },
    { LV_DIR_ALL, "all" },
    // Shorthand
    { LV_DIR_BOTTOM, "btm" },
    { LV_DIR_HOR, "hor" },
    { LV_DIR_VER, "ver" },
};
HASP_ENUM_HANDLER(dir, "direction")

// Scrollbar Display Mode
inline constexpr HaspEnums::Mapping array_scrollbar_mode[] = {
    // Canonical
    { LV_SCROLLBAR_MODE_OFF, "off" },
    { LV_SCROLLBAR_MODE_ON, "on" },
    { LV_SCROLLBAR_MODE_AUTO, "auto" },
    { LV_SCROLLBAR_MODE_ACTIVE, "active" },
    // Shorthand
    { LV_SCROLLBAR_MODE_ACTIVE, "act" },
};
HASP_ENUM_HANDLER(scrollbar_mode, "scrollbar mode")

// Scroll Snapping Behavior
inline constexpr HaspEnums::Mapping array_scroll_snap[] = {
    // Canonical
    { LV_SCROLL_SNAP_NONE, "none" },
    { LV_SCROLL_SNAP_START, "start" },
    { LV_SCROLL_SNAP_CENTER, "center" },
    { LV_SCROLL_SNAP_END, "end" },
};
HASP_ENUM_HANDLER(scroll_snap, "scroll snap")

// Text Alignment (Inside Labels/Buttons)
inline constexpr HaspEnums::Mapping array_text_align[] = {
    // Canonical
    { LV_TEXT_ALIGN_LEFT, "left" },
    { LV_TEXT_ALIGN_CENTER, "center" },
    { LV_TEXT_ALIGN_RIGHT, "right" },
    { LV_TEXT_ALIGN_AUTO, "auto" },
};
HASP_ENUM_HANDLER(text_align, "text alignment")

// Text Decoration (Bitmask)
inline constexpr HaspEnums::Mapping array_text_decor[] = {
    // Canonical
    { LV_TEXT_DECOR_NONE, "none" },
    { LV_TEXT_DECOR_UNDERLINE, "underline" },
    { LV_TEXT_DECOR_STRIKETHROUGH, "strikethrough" },
    // Shorthand
    { LV_TEXT_DECOR_UNDERLINE, "under" },
    { LV_TEXT_DECOR_STRIKETHROUGH, "strike" },
};
HASP_ENUM_HANDLER(text_decor, "text decoration")

// Visual Blend Mode (Layer Effects)
inline constexpr HaspEnums::Mapping array_blend_mode[] = {
    // Canonical
    { LV_BLEND_MODE_NORMAL, "normal" },
    { LV_BLEND_MODE_ADDITIVE, "additive" },
    { LV_BLEND_MODE_SUBTRACTIVE, "subtractive" },
    { LV_BLEND_MODE_MULTIPLY, "multiply" },
    // Shorthand
    { LV_BLEND_MODE_ADDITIVE, "add" },
    { LV_BLEND_MODE_SUBTRACTIVE, "sub" },
    { LV_BLEND_MODE_MULTIPLY, "mul" },
};
HASP_ENUM_HANDLER(blend_mode, "blend mode")

// Border Selections (Border Sides)
inline constexpr HaspEnums::Mapping array_border_side[] = {
    // Canonical
    { LV_BORDER_SIDE_NONE, "none" },
    { LV_BORDER_SIDE_TOP, "top" },
    { LV_BORDER_SIDE_BOTTOM, "bottom" },
    { LV_BORDER_SIDE_LEFT, "left" },
    { LV_BORDER_SIDE_RIGHT, "right" },
    { LV_BORDER_SIDE_INTERNAL, "internal" },
    // Shorthand
    { LV_BORDER_SIDE_BOTTOM, "btm" },
    { LV_BORDER_SIDE_INTERNAL, "int" },
};
HASP_ENUM_HANDLER(border_side, "border side")

// ==========================================
// CATEGORY 2: FLEX & GRID LAYOUT ENUMS
// ==========================================

// Flex Directions (Flow)
inline constexpr HaspEnums::Mapping array_flex_flow[] = {
    // Canonical
    { LV_FLEX_FLOW_ROW, "row" },
    { LV_FLEX_FLOW_COLUMN, "column" },
    { LV_FLEX_FLOW_ROW_WRAP, "row_wrap" },
    { LV_FLEX_FLOW_ROW_REVERSE, "row_reverse" },
    { LV_FLEX_FLOW_ROW_WRAP_REVERSE, "row_wrap_reverse" },
    { LV_FLEX_FLOW_COLUMN_WRAP, "column_wrap" },
    { LV_FLEX_FLOW_COLUMN_REVERSE, "column_reverse" },
    { LV_FLEX_FLOW_COLUMN_WRAP_REVERSE, "column_wrap_reverse" },
    // Shorthand
    { LV_FLEX_FLOW_ROW_REVERSE, "row_rev" },
    { LV_FLEX_FLOW_ROW_WRAP_REVERSE, "row_wrap_rev" },
    { LV_FLEX_FLOW_COLUMN_WRAP, "col_wrap" },
    { LV_FLEX_FLOW_COLUMN_REVERSE, "col_rev" },
    { LV_FLEX_FLOW_COLUMN_WRAP_REVERSE, "col_wrap_rev" },
};
HASP_ENUM_HANDLER(flex_flow, "flex flow")

// Flex Alignment (Main, Cross, Track)
inline constexpr HaspEnums::Mapping array_flex_align[] = {
    // Canonical
    { LV_FLEX_ALIGN_START, "start" },
    { LV_FLEX_ALIGN_CENTER, "center" },
    { LV_FLEX_ALIGN_END, "end" },
    { LV_FLEX_ALIGN_SPACE_EVENLY, "space_evenly" },
    { LV_FLEX_ALIGN_SPACE_BETWEEN, "space_between" },
    { LV_FLEX_ALIGN_SPACE_AROUND, "space_around" },
    // Shorthand
    { LV_FLEX_ALIGN_SPACE_EVENLY, "evenly" },
    { LV_FLEX_ALIGN_SPACE_BETWEEN, "between" },
    { LV_FLEX_ALIGN_SPACE_AROUND, "around" },
};
HASP_ENUM_HANDLER(flex_align, "flex alignment")

// Grid Alignment (Row & Column)
inline constexpr HaspEnums::Mapping array_grid_align[] = {
    // Canonical
    { LV_GRID_ALIGN_START, "start" },
    { LV_GRID_ALIGN_CENTER, "center" },
    { LV_GRID_ALIGN_END, "end" },
    { LV_GRID_ALIGN_STRETCH, "stretch" },
    { LV_GRID_ALIGN_SPACE_EVENLY, "space_evenly" },
    { LV_GRID_ALIGN_SPACE_BETWEEN, "space_between" },
    { LV_GRID_ALIGN_SPACE_AROUND, "space_around" },
    // Shorthand
    { LV_GRID_ALIGN_SPACE_EVENLY, "evenly" },
    { LV_GRID_ALIGN_SPACE_BETWEEN, "between" },
    { LV_GRID_ALIGN_SPACE_AROUND, "around" },
};
HASP_ENUM_HANDLER(grid_align, "grid alignment")

// ==========================================
// CATEGORY 3: WIDGET SPECIFIC ENUMS
// ==========================================

// Label Long Mode (Text behavior on overflow)
inline constexpr HaspEnums::Mapping array_label_long_mode[] = {
    // Canonical
    { LV_LABEL_LONG_MODE_WRAP, "wrap" },
    { LV_LABEL_LONG_MODE_DOTS, "dots" },
    { LV_LABEL_LONG_MODE_SCROLL, "scroll" },
    { LV_LABEL_LONG_MODE_SCROLL_CIRCULAR, "circular" },
    { LV_LABEL_LONG_MODE_CLIP, "clip" },
    // Shorthand
    { LV_LABEL_LONG_MODE_SCROLL_CIRCULAR, "circ" },
};
HASP_ENUM_HANDLER(label_long_mode, "label long mode")

// Bar Mode (Progress bar)
inline constexpr HaspEnums::Mapping array_bar_mode[] = {
    // Canonical
    { LV_BAR_MODE_NORMAL, "normal" },
    { LV_BAR_MODE_SYMMETRICAL, "symmetrical" },
    { LV_BAR_MODE_RANGE, "range" },
    // Shorthand
    { LV_BAR_MODE_SYMMETRICAL, "sym" },
};
HASP_ENUM_HANDLER(bar_mode, "bar mode")

// Slider Orientation
inline constexpr HaspEnums::Mapping array_slider_orientation[] = {
    // Canonical
    { LV_SLIDER_ORIENTATION_AUTO, "auto" },
    { LV_SLIDER_ORIENTATION_HORIZONTAL, "horizontal" },
    { LV_SLIDER_ORIENTATION_VERTICAL, "vertical" },
    // Shorthand
    { LV_SLIDER_ORIENTATION_HORIZONTAL, "hor" },
    { LV_SLIDER_ORIENTATION_VERTICAL, "ver" },
};
HASP_ENUM_HANDLER(slider_orientation, "slider orientation")

// Image Inner Alignment (LVGL v9 image modes)
inline constexpr HaspEnums::Mapping array_image_align[] = {
    // Canonical
    { LV_IMAGE_ALIGN_DEFAULT, "default" },
    { LV_IMAGE_ALIGN_CENTER, "center" },
    { LV_IMAGE_ALIGN_TILE, "tile" },
};
HASP_ENUM_HANDLER(image_align, "image align")

// Arc Mode
inline constexpr HaspEnums::Mapping array_arc_mode[] = {
    // Canonical
    { LV_ARC_MODE_NORMAL, "normal" },
    { LV_ARC_MODE_SYMMETRICAL, "symmetrical" },
    { LV_ARC_MODE_REVERSE, "reverse" },
    // Shorthand
    { LV_ARC_MODE_SYMMETRICAL, "sym" },
    { LV_ARC_MODE_REVERSE, "rev" },
};
HASP_ENUM_HANDLER(arc_mode, "arc mode")

#undef HASP_ENUM_HANDLER

inline const HaspProperties::Mapping property_handlers[] = {
    { LV_PROPERTY_ARC_MODE, decode_arc_mode, nullptr },
    { LV_PROPERTY_BAR_MODE, decode_bar_mode, nullptr },
    { LV_PROPERTY_DROPDOWN_DIR, decode_dir, nullptr },
    { LV_PROPERTY_IMAGE_INNER_ALIGN, decode_image_align, nullptr },
    { LV_PROPERTY_IMAGE_BLEND_MODE, decode_blend_mode, nullptr },
    { LV_PROPERTY_LABEL_LONG_MODE, decode_label_long_mode, nullptr },
    { LV_PROPERTY_OBJ_ALIGN, decode_align, nullptr },
    { LV_PROPERTY_OBJ_SCROLLBAR_MODE, decode_scrollbar_mode, nullptr },
    { LV_PROPERTY_OBJ_SCROLL_DIR, decode_dir, nullptr },
    { LV_PROPERTY_OBJ_SCROLL_SNAP_X, decode_scroll_snap, nullptr },
    { LV_PROPERTY_OBJ_SCROLL_SNAP_Y, decode_scroll_snap, nullptr },
    { LV_PROPERTY_SPINBOX_DIGIT_STEP_DIRECTION, decode_dir, nullptr },
    { LV_PROPERTY_TABVIEW_TAB_BAR_POSITION, decode_dir, nullptr },
    // { LV_PROPERTY_SLIDER_ORIENTATION, decode_slider_orientation, nullptr },
    // { LV_PROPERTY_BARCODE_DIRECTION, decode_dir, nullptr },
    { LV_PROPERTY_STYLE_ALIGN, decode_align, nullptr },
    //    { LV_PROPERTY_STYLE_BG_GRAD_DIR, decode_grad_dir, nullptr },
    { LV_PROPERTY_STYLE_TEXT_ALIGN, decode_text_align, nullptr },
    { LV_PROPERTY_STYLE_TEXT_DECOR, decode_text_decor, nullptr },
    //  { LV_PROPERTY_STYLE_TEXT_LEADING_TRIM, decode_text_leading_trim, nullptr },
    { LV_PROPERTY_STYLE_BASE_DIR, decode_base_dir, nullptr },
    { LV_PROPERTY_STYLE_BLEND_MODE, decode_blend_mode, nullptr },
    { LV_PROPERTY_STYLE_BLUR_QUALITY, decode_blur_quality, nullptr },
    { LV_PROPERTY_STYLE_DROP_SHADOW_QUALITY, decode_blur_quality, nullptr },
    { LV_PROPERTY_STYLE_BORDER_SIDE, decode_border_side, nullptr },
    { LV_PROPERTY_STYLE_FLEX_FLOW, decode_flex_flow, nullptr },
    { LV_PROPERTY_STYLE_FLEX_MAIN_PLACE, decode_flex_align, nullptr },
    { LV_PROPERTY_STYLE_FLEX_CROSS_PLACE, decode_flex_align, nullptr },
    { LV_PROPERTY_STYLE_FLEX_TRACK_PLACE, decode_flex_align, nullptr },
    { LV_PROPERTY_STYLE_GRID_COLUMN_ALIGN, decode_grid_align, nullptr },
    { LV_PROPERTY_STYLE_GRID_ROW_ALIGN, decode_grid_align, nullptr },
    { LV_PROPERTY_STYLE_GRID_CELL_X_ALIGN, decode_grid_align, nullptr },
    { LV_PROPERTY_STYLE_GRID_CELL_Y_ALIGN, decode_grid_align, nullptr },
};

inline constexpr size_t property_handler_count = sizeof(property_handlers) / sizeof(property_handlers[0]);

}  // namespace HaspEnums
