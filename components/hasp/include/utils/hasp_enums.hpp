#pragma once
#include "lvgl.h"
#include <cstddef>
#include <cstdint>
#include <strings.h>  // strcasecmp

#if LV_USE_OBJ_PROPERTY
#else
#pragma message("LV_USE_OBJ_PROPERTY is disabled, object properties cannot be set or queried by name")
#endif

/**
 * @brief Maps a single enum/integer constant to a string label (canonical or shorthand).
 *
 * Entries are stored in Flash (.rodata). For encoding, the first entry matching
 * `value` is treated as the canonical string, so list canonical names first.
 */
struct EnumMapping
{
    int32_t value;
    const char *name;
};

/**
 * @brief Decodes a string label into its integer enum value using a mapping table.
 *
 * Performs a case-insensitive comparison against `entries[0..count-1]`. When a
 * match is found, writes the mapped value to `out_value` and returns true. If
 * `input` or `entries` is null or no entry matches, returns false and leaves
 * `out_value` untouched.
 *
 * @param input     Null-terminated label string to decode.
 * @param entries   Pointer to the first element of the mapping array.
 * @param count     Number of entries in `entries`.
 * @param out_value Output reference receiving the decoded `int32_t` enum value on match.
 * @return true if a matching label was found, false otherwise.
 */
inline bool decode_enum(const char *input, const EnumMapping *entries, size_t count, int32_t &out_value)
{
    if (!input || !entries) {
        return false;
    }
    for (size_t i = 0; i < count; ++i) {
        if (strcasecmp(input, entries[i].name) == 0) {
            out_value = entries[i].value;
            return true;
        }
    }
    return false;
}

/**
 * @brief Overload of `decode_enum` accepting a fixed-size mapping array by reference.
 *
 * Deduces the array length `N` automatically so callers do not need to pass `count`.
 *
 * @tparam N        Number of elements in `table`.
 * @param input     Null-terminated label string to decode.
 * @param table     Fixed-size array of `EnumMapping` entries.
 * @param out_value Output reference receiving the decoded `int32_t` enum value on match.
 * @return true if a matching label was found, false otherwise.
 */
template <size_t N> inline bool decode_enum(const char *input, const EnumMapping (&table)[N], int32_t &out_value)
{
    return decode_enum(input, table, N, out_value);
}

/**
 * @brief Encodes an integer enum value into its first (canonical) string label.
 *
 * Scans `entries[0..count-1]` and sets `out_name` to the first entry whose
 * `value` matches. Because canonical entries are listed first in each table,
 * encoding always produces the canonical label. Leaves `out_name` untouched if
 * `value` is not found.
 *
 * @param value    Integer enum value to encode.
 * @param entries  Pointer to the first element of the mapping array.
 * @param count    Number of entries in `entries`.
 * @param out_name Output reference receiving the canonical string pointer on match.
 * @return true if `value` was found in the table, false otherwise.
 */
inline bool encode_enum(int32_t value, const EnumMapping *entries, size_t count, const char *&out_name)
{
    if (!entries) {
        return false;
    }
    for (size_t i = 0; i < count; ++i) {
        if (entries[i].value == value) {
            out_name = entries[i].name;
            return true;
        }
    }
    return false;
}

/**
 * @brief Overload of `encode_enum` accepting a fixed-size mapping array by reference.
 *
 * Deduces the array length `N` automatically so callers do not need to pass `count`.
 *
 * @tparam N       Number of elements in `table`.
 * @param value    Integer enum value to encode.
 * @param table    Fixed-size array of `EnumMapping` entries.
 * @param out_name Output reference receiving the canonical string pointer on match.
 * @return true if `value` was found in the table, false otherwise.
 */
template <size_t N> inline bool encode_enum(int32_t value, const EnumMapping (&table)[N], const char *&out_name)
{
    return encode_enum(value, table, N, out_name);
}

/**
 * @brief Populates an `lv_property_t` from a string value using a given enum table.
 *
 * Decodes `str` via `table`. On success, sets `prop.id = prop_id` and stores the
 * decoded enum in `prop.num`, returning true. On invalid input, leaves `prop`
 * untouched and returns false.
 *
 * @tparam N       Number of elements in `table`.
 * @param prop     Target `lv_property_t` to populate on success.
 * @param prop_id  LVGL property ID to assign to `prop.id`.
 * @param str      Input string value to decode.
 * @param table    Enum mapping table for this property.
 * @return true if decoded and applied, false if `str` is invalid or not found.
 */
template <size_t N>
inline bool apply_enum_prop(lv_property_t &prop, uint32_t prop_id, const char *str, const EnumMapping (&table)[N])
{
    int32_t val = 0;
    if (!decode_enum(str, table, val)) {
        return false;
    }
    prop.id = prop_id;
    prop.num = val;
    return true;
}

/**
 * @brief Serializes an enum-backed `lv_property_t` to its canonical string label.
 *
 * Looks up `prop.num` in `table` and sets `out_str` to the canonical string
 * pointer in Flash (.rodata). Returns false if `prop.num` has no matching entry.
 *
 * @tparam N       Number of elements in `table`.
 * @param prop     Source `lv_property_t` holding the enum in `prop.num`.
 * @param table    Enum mapping table for this property.
 * @param out_str  Output reference receiving the canonical string pointer on success.
 * @return true if serialized, false if `prop.num` is not found in `table`.
 */
template <size_t N>
inline bool serialize_enum_prop(const lv_property_t &prop, const EnumMapping (&table)[N], const char *&out_str)
{
    return encode_enum(prop.num, table, out_str);
}

// ==========================================
// CATEGORY 1: GENERAL OBJECT & STYLE ENUMS
// ==========================================

// Base Object Alignment
constexpr EnumMapping array_align[] = {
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

// Directions (Paddings, Layouts, etc.)
constexpr EnumMapping array_dir[] = {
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

// Scrollbar Display Mode
constexpr EnumMapping array_scrollbar_mode[] = {
    // Canonical
    { LV_SCROLLBAR_MODE_OFF, "off" },
    { LV_SCROLLBAR_MODE_ON, "on" },
    { LV_SCROLLBAR_MODE_AUTO, "auto" },
    { LV_SCROLLBAR_MODE_ACTIVE, "active" },
    // Shorthand
    { LV_SCROLLBAR_MODE_ACTIVE, "act" },
};

// Scroll Snapping Behavior
constexpr EnumMapping array_scroll_snap[] = {
    // Canonical
    { LV_SCROLL_SNAP_NONE, "none" },
    { LV_SCROLL_SNAP_START, "start" },
    { LV_SCROLL_SNAP_CENTER, "center" },
    { LV_SCROLL_SNAP_END, "end" },
};

// Text Alignment (Inside Labels/Buttons)
constexpr EnumMapping array_text_align[] = {
    // Canonical
    { LV_TEXT_ALIGN_LEFT, "left" },
    { LV_TEXT_ALIGN_CENTER, "center" },
    { LV_TEXT_ALIGN_RIGHT, "right" },
    { LV_TEXT_ALIGN_AUTO, "auto" },
};

// Text Decoration (Bitmask)
constexpr EnumMapping array_text_decor[] = {
    // Canonical
    { LV_TEXT_DECOR_NONE, "none" },
    { LV_TEXT_DECOR_UNDERLINE, "underline" },
    { LV_TEXT_DECOR_STRIKETHROUGH, "strikethrough" },
    // Shorthand
    { LV_TEXT_DECOR_UNDERLINE, "under" },
    { LV_TEXT_DECOR_STRIKETHROUGH, "strike" },
};

// Visual Blend Mode (Layer Effects)
constexpr EnumMapping array_blend_mode[] = {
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

// Border Selections (Border Sides)
constexpr EnumMapping array_border_side[] = {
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

// ==========================================
// CATEGORY 2: FLEX & GRID LAYOUT ENUMS
// ==========================================

// Flex Directions (Flow)
constexpr EnumMapping array_flex_flow[] = {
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

// Flex Alignment (Main, Cross, Track)
constexpr EnumMapping array_flex_align[] = {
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

// Grid Alignment (Row & Column)
constexpr EnumMapping array_grid_align[] = {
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

// ==========================================
// CATEGORY 3: WIDGET SPECIFIC ENUMS
// ==========================================

// Label Long Mode (Text behavior on overflow)
constexpr EnumMapping array_label_long_mode[] = {
    // Canonical
    { LV_LABEL_LONG_MODE_WRAP, "wrap" },
    { LV_LABEL_LONG_MODE_DOTS, "dots" },
    { LV_LABEL_LONG_MODE_SCROLL, "scroll" },
    { LV_LABEL_LONG_MODE_SCROLL_CIRCULAR, "circular" },
    { LV_LABEL_LONG_MODE_CLIP, "clip" },
    // Shorthand
    { LV_LABEL_LONG_MODE_SCROLL_CIRCULAR, "circ" },
};

// Bar Mode (Progress bar)
constexpr EnumMapping array_bar_mode[] = {
    // Canonical
    { LV_BAR_MODE_NORMAL, "normal" },
    { LV_BAR_MODE_SYMMETRICAL, "symmetrical" },
    { LV_BAR_MODE_RANGE, "range" },
    // Shorthand
    { LV_BAR_MODE_SYMMETRICAL, "sym" },
};

// Slider Orientation
constexpr EnumMapping array_slider_orientation[] = {
    // Canonical
    { LV_SLIDER_ORIENTATION_AUTO, "auto" },
    { LV_SLIDER_ORIENTATION_HORIZONTAL, "horizontal" },
    { LV_SLIDER_ORIENTATION_VERTICAL, "vertical" },
    // Shorthand
    { LV_SLIDER_ORIENTATION_HORIZONTAL, "hor" },
    { LV_SLIDER_ORIENTATION_VERTICAL, "ver" },
};

// Image Inner Alignment (LVGL v9 image modes)
constexpr EnumMapping array_image_align[] = {
    // Canonical
    { LV_IMAGE_ALIGN_DEFAULT, "default" },
    { LV_IMAGE_ALIGN_CENTER, "center" },
    { LV_IMAGE_ALIGN_TILE, "tile" },
};

// Arc Mode
constexpr EnumMapping array_arc_mode[] = {
    // Canonical
    { LV_ARC_MODE_NORMAL, "normal" },
    { LV_ARC_MODE_SYMMETRICAL, "symmetrical" },
    { LV_ARC_MODE_REVERSE, "reverse" },
    // Shorthand
    { LV_ARC_MODE_SYMMETRICAL, "sym" },
    { LV_ARC_MODE_REVERSE, "rev" },
};