#include "HaspObjects.hpp"
#include "Hasp.hpp"  // Complete definition of Hasp

#include "src/widgets/roller/lv_roller_private.h"

#include "props/HaspColors.hpp"
#include "props/HaspCoords.hpp"
#include "props/HaspEnums.hpp"
#include "props/HaspProperties.hpp"

#include <cctype>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

#include "esp_log.h"

static const char *TAG = "OBJS";

using lv_create_fn_t = lv_obj_t *(*)(lv_obj_t *);

/** Roller missing getter/setters **/

lv_roller_mode_t my_roller_get_mode(const lv_obj_t *obj)
{
    LV_CHECK_OBJ(obj, &lv_roller_class, return LV_ROLLER_MODE_NORMAL);

    const lv_roller_t *roller = (const lv_roller_t *)obj;
    return roller->mode;
}

const char *my_roller_get_options(const lv_obj_t *obj)
{
    LV_CHECK_OBJ(obj, &lv_roller_class, return NULL);

    const lv_roller_t *roller = (const lv_roller_t *)obj;
    const char *options = lv_roller_get_options(obj);

    if (roller->mode == LV_ROLLER_MODE_INFINITE) {
        for (uint32_t i = 1; i < roller->inf_page_cnt; i++) {
            options = strchr(options, '\n') + 1;
        }
    }

    return options;
}

void my_roller_set_options(lv_obj_t *obj, const char *options)
{
    LV_CHECK_OBJ(obj, &lv_roller_class, return);
    LV_CHECK_ARG(options != NULL, return);

    lv_roller_set_options(obj, options, my_roller_get_mode(obj));
}

void my_roller_set_mode(lv_obj_t *obj, lv_roller_mode_t mode)
{
    LV_CHECK_OBJ(obj, &lv_roller_class, return);

    const char *options = my_roller_get_options(obj);
    lv_roller_set_options(obj, options, mode);
}

static lv_obj_t *my_roller_create(lv_obj_t *parent)
{
    lv_obj_t *obj = lv_roller_create(parent);
    if (obj == NULL)
        return NULL;

    lv_roller_set_options(obj, "", LV_ROLLER_MODE_NORMAL);
    return obj;
}

/** Object Factory **/

struct lv_obj_factory_entry_t
{
    const char *name;
    lv_create_fn_t create;
    const lv_obj_class_t *class_p;
};

// clang-format off
static const lv_obj_factory_entry_t lv_obj_factory[] = {
    {"label",        lv_label_create,        &lv_label_class},
    {"button",       lv_button_create,       &lv_button_class},
    {"buttonmatrix", lv_buttonmatrix_create, &lv_buttonmatrix_class},
    {"switch",       lv_switch_create,       &lv_switch_class},
    {"checkbox",     lv_checkbox_create,     &lv_checkbox_class},
    {"bar",          lv_bar_create,          &lv_bar_class},
    {"slider",       lv_slider_create,       &lv_slider_class},
    {"arc",          lv_arc_create,          &lv_arc_class},
    {"arclabel",     lv_arclabel_create,     &lv_arclabel_class},
    {"roller",       my_roller_create,       &lv_roller_class},
    {"dropdown",     lv_dropdown_create,     &lv_dropdown_class},
    {"object",       lv_obj_create,          &lv_obj_class},
    {"textarea",     lv_textarea_create,     &lv_textarea_class},
    {"spinner",      lv_spinner_create,      &lv_spinner_class},
    {"spinbox",      lv_spinbox_create,      &lv_spinbox_class},
    {"table",        lv_table_create,        &lv_table_class},
    {"image",        lv_image_create,        &lv_image_class},
    {"animimage",    lv_animimg_create,      &lv_animimg_class},
    // These have special children that are also objects lv_classname_add_childname()
    {"tabview",      lv_tabview_create,      &lv_tabview_class},
    {"tileview",     lv_tileview_create,     &lv_tileview_class},
    {"spangroup",    lv_spangroup_create,    &lv_spangroup_class},
};
// clang-format on

namespace {

std::string make_dot_name(const char *seg)
{
    const char *base = (seg[0] == '.') ? (seg + 1) : seg;
    std::string dotted;
    dotted.reserve(1 + std::strlen(base));
    dotted.push_back('.');
    dotted.append(base);
    return dotted;
}

static bool is_metadata_key(const char *key)
{
    if (!key || !*key) {
        return false;
    }

    return strcmp(key, "name") == 0 || strcmp(key, "class") == 0 || strcmp(key, "comment") == 0 ||
           strcmp(key, "page") == 0 || strcmp(key, "delete") == 0;
}
}  // namespace

HaspObjects::HaspObjects(Hasp &parent) : parent(parent)
{}

// Resolve a property name (e.g. "text", "scrollbar_mode") to its LVGL property ID.
// Requires CONFIG_LV_USE_OBJ_PROPERTY and CONFIG_LV_USE_OBJ_PROPERTY_NAME.
lv_prop_id_t HaspObjects::get_property_id(lv_obj_t *obj, const char *name)
{
    if (!obj || !name || !*name)
        return LV_PROPERTY_ID_INVALID;

#if LV_USE_OBJ_PROPERTY && LV_USE_OBJ_PROPERTY_NAME
    return lv_obj_property_get_id(obj, name);
#else
    (void)obj;
    (void)name;
    return LV_PROPERTY_ID_INVALID;
#endif
}

void HaspObjects::init()
{}

bool HaspObjects::parse(JsonObjectConst json, HaspParseContext &ctx)
{
    HASP_LOCK_GUARD(ctx, false);

    if (json.isNull()) {
        return false;
    }

    // context isn't intialized yet, current_page was set to nullptr in calling function
    if (ctx.current_page == nullptr) {
        ctx.current_page = parent.current_page();
    }

    lv_obj_t *obj = find_and_delete_or_create(json, ctx);
    if (!obj) {
        return false;
    }

    lv_part_t part = LV_PART_MAIN;
    lv_state_t state = LV_STATE_DEFAULT;
    lv_property_t prop = {};

    for (JsonPairConst keyValue : json) {
        const char *key = keyValue.key().c_str();
        if (!key || !*key || is_metadata_key(key)) {
            continue;
        }

        const JsonVariantConst val = keyValue.value();

        // Check if the style property is null then reset it
        if (val.isNull()) {
            reset_property(obj, key, part, state);
            continue;
        }

        // Decode json value into the property struct, true on success
        if (json_to_property(obj, key, val, part, state, prop, ctx)) {
            lv_obj_set_property(obj, &prop);
            continue;
        }
    }

    return true;
}

const char *HaspObjects::get_name(lv_obj_t *obj) const
{
    return lv_obj_get_name(obj);
}

/**
 * @brief Validates character rules for an object name or page name.
 *
 * Allows `A-Z`, `a-z`, `0-9`, `-`, and `_`. For object names (`is_pagename == false`),
 * a single leading `.` is permitted for local names and stripped before character
 * validation; bare `.` and empty strings are rejected. Page names (`is_pagename == true`)
 * cannot start with `.`.
 *
 * @param name Candidate name string to validate.
 * @param is_pagename True when validating a page name, false for an object name.
 * @return true if the name matches the allowed syntax, false otherwise.
 */
bool HaspObjects::is_valid_base_name(const char *name, bool is_pagename) const
{
    if (!name || !*name) {
        return false;
    }

    const bool skip_dot = !is_pagename && (name[0] == '.');
    const char *s = skip_dot ? (name + 1) : name;

    if (!*s) {
        return false;  // Rejects bare "." on objects as well as empty strings
    }

    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(s); *p != '\0'; ++p) {
        const unsigned char c = *p;
        const bool is_alpha_num = std::isalnum(c) != 0;  // A-Z, a-z, 0-9
        const bool is_allowed_punct = (c == '-' || c == '_');
        if (!is_alpha_num && !is_allowed_punct) {
            return false;
        }
    }

    return true;
}

/**
 * @brief Checks whether a new object name does not conflict with existing pages or objects.
 *
 * Enforces that `"name"` and `".name"` never coexist on the same page screen,
 * rejects names matching an existing page, and checks local sibling uniqueness
 * under `parent_obj` for `.local` names.
 *
 * @param parent_obj Parent LVGL object where the new object would be attached.
 * @param name Candidate object name (global or `.local`).
 * @return true if the name is available for a new object, false if a conflict exists.
 */
bool HaspObjects::name_is_available(lv_obj_t *parent_obj, const char *name) const
{
    if (!parent_obj || !name || !*name) {
        return false;
    }

    const bool local = (name[0] == '.');
    const char *base_name = local ? (name + 1) : name;
    if (!*base_name) {
        return false;  // Reject bare "."
    }

    // Reject if a page already uses this base name
    if (parent.pages.getByName(base_name) != nullptr) {
        return false;
    }

    lv_obj_t *page = lv_obj_get_screen(parent_obj);
    if (!page) {
        return false;
    }

    // Prevent both global `base_name` and local `.base_name` from existing on this page
    if (lv_obj_find_by_name(page, base_name) != nullptr) {
        return false;
    }

    std::string local_name;
    local_name.reserve(1 + std::strlen(base_name));
    local_name.push_back('.');
    local_name.append(base_name);

    if (lv_obj_find_by_name(page, local_name.c_str()) != nullptr) {
        return false;
    }

    if (local) {
        // Local name must also be unique among direct children of `parent_obj`
        if (lv_obj_get_child_by_name(parent_obj, local_name.c_str()) != nullptr) {
            return false;
        }
    }

    return true;
}

/**
 * @brief Finds an LVGL object by local or page-global name.
 *
 * For local names starting with `.`, searches only direct children of `parent`.
 * For global names without a leading `.`, resolves the parent screen via
 * `lv_obj_get_screen(parent)` and searches across that page hierarchy.
 *
 * @param parent Reference LVGL object (page/screen or parent container).
 * @param name Target object name (local `.name` or global `name`).
 * @return Pointer to the matching `lv_obj_t`, or `nullptr` if not found or invalid.
 */
lv_obj_t *HaspObjects::find(lv_obj_t *parent_obj, const char *name) const
{
    if (!name || !*name || !parent_obj) {
        ESP_LOGW(TAG, "Invalid parameters for object lookup: %s", (name && *name) ? name : "nullptr");
        return nullptr;
    }

    lv_obj_t *obj = nullptr;

    if (name[0] == '.') {
        obj = lv_obj_get_child_by_name(parent_obj, name);  // local name among direct children
    } else {
        lv_obj_t *screen = lv_obj_get_screen(parent_obj);
        if (!screen) {
            ESP_LOGW(TAG, "Screen not found for global lookup of '%s'", name);
            return nullptr;
        }
        obj = lv_obj_find_by_name(screen, name);  // page global name across screen
    }

    // if (obj) {
    //     ESP_LOGI(TAG, "Found object '%s' by name", name);
    // } else {
    //     ESP_LOGW(TAG, "Object '%s' not found", name);
    // }

    return obj;
}

lv_obj_t *HaspObjects::create(lv_obj_t *parent, const char *cls, const char *name, HaspParseContext &ctx) const
{
    HASP_LOCK_GUARD(ctx, nullptr);

    if (parent == nullptr || cls == nullptr || name == nullptr) {
        ESP_LOGW(TAG,
            "Invalid parameters for object creation: parent=%p, class=%s, name=%s",
            parent,
            cls ? cls : "nullptr",
            name ? name : "nullptr");
        return nullptr;
    }

    lv_obj_t *obj = nullptr;
    for (const auto &entry : lv_obj_factory) {
        if (strcmp(cls, entry.name) == 0) {
            obj = entry.create(parent);
            if (obj) {
                lv_obj_set_name(obj, name);
                ESP_LOGD(TAG, "Created object '%s' of class '%s'", name, cls);
                return obj;
            } else {
                ESP_LOGW(TAG, "Failed to create object '%s' of class '%s'", name, cls);
                return nullptr;
            }
        }
    }

    ESP_LOGW(TAG, "Unknown object class: %s", cls);
    return nullptr;
}

/**
 * @brief Resolves a slash-delimited object identifier path to an LVGL object.
 *
 * The optional first segment may match a page name; otherwise traversal starts
 * from `context.current_page`. The first object segment may match either a
 * direct local child or a page-global object. All subsequent object segments must
 * resolve as local direct children. Leading dots on segments are optional in
 * the path string.
 *
 * @param identifier Slash-separated identifier path (e.g. `"page/obj/sub1/sub2"`).
 * @param ctx Parse context holding `current_page` and used by the dispatch guard.
 * @return Resolved `lv_obj_t *`, or `nullptr` if invalid or not found.
 */
lv_obj_t *HaspObjects::resolve_identifier(const char *identifier, HaspParseContext &ctx) const
{
    HASP_LOCK_GUARD(ctx, nullptr);

    if (!identifier || !*identifier) {
        return nullptr;
    }

    std::string_view path(identifier);
    if (path.front() == '/' || path.back() == '/') {
        ESP_LOGW(TAG, "Invalid identifier path '%s': leading or trailing '/'", identifier);
        return nullptr;
    }

    lv_obj_t *curr = nullptr;
    bool first_segment = true;
    bool first_object = true;

    size_t pos = 0;
    while (pos < path.size()) {
        const size_t slash = path.find('/', pos);
        const std::string_view seg_view =
            (slash == std::string_view::npos) ? path.substr(pos) : path.substr(pos, slash - pos);

        if (seg_view.empty()) {
            ESP_LOGW(TAG, "Invalid identifier path '%s': empty segment", identifier);
            return nullptr;
        }

        std::string seg(seg_view);

        if (first_segment) {
            first_segment = false;
            lv_obj_t *page_obj = parent.pages.getByName(seg.c_str());
            if (page_obj != nullptr) {
                curr = page_obj;
                if (slash == std::string_view::npos) {
                    return curr;  // Path was just a page name
                }
                pos = slash + 1;
                continue;
            }

            curr = ctx.current_page;
            if (!curr) {
                ESP_LOGW(TAG, "No active page to resolve identifier '%s'", identifier);
                return nullptr;
            }
        }

        if (!is_valid_base_name(seg.c_str(), false)) {
            ESP_LOGW(TAG, "Invalid segment '%s' in path '%s'", seg.c_str(), identifier);
            return nullptr;
        }

        const char *base_name = (seg[0] == '.') ? (seg.c_str() + 1) : seg.c_str();

        if (first_object) {
            first_object = false;
            // First object can be either local (direct child of curr) or global (on screen)
            const std::string dot_name = make_dot_name(seg.c_str());
            lv_obj_t *local_match = lv_obj_get_child_by_name(curr, dot_name.c_str());
            lv_obj_t *screen = lv_obj_get_screen(curr);
            lv_obj_t *global_match = screen ? lv_obj_find_by_name(screen, base_name) : nullptr;

            curr = local_match ? local_match : global_match;
        } else {
            // Subsequent object segments must be local direct children
            const std::string dot_name = make_dot_name(seg.c_str());
            curr = lv_obj_get_child_by_name(curr, dot_name.c_str());
        }

        if (!curr) {
            ESP_LOGW(TAG, "Failed to resolve segment '%s' in path '%s'", seg.c_str(), identifier);
            return nullptr;
        }

        if (slash == std::string_view::npos) {
            break;
        }
        pos = slash + 1;
    }

    return curr;
}

/**
 * @brief Builds a canonical slash-delimited identifier path for an LVGL object
 * by walking upward through parent objects to its owning page/screen.
 *
 * Local names (prefixed with `.`) push their base name without the leading dot
 * and continue walking up via `lv_obj_get_parent`. Global names push their name,
 * prepend the screen/page name when available, and stop.
 *
 * @param obj Target LVGL object to describe.
 * @return Identifier path string (e.g. `"p1/card1/row1/label1"`), or empty string if invalid.
 */
std::string HaspObjects::get_identifier(lv_obj_t *obj) const
{
    if (!obj) {
        return {};
    }

    lv_obj_t *parent_obj = lv_obj_get_parent(obj);
    if (!parent_obj) {
        // `obj` is a top-level screen/page
        const char *page_name = parent.pages.get_name(obj);
        return (page_name && *page_name) ? std::string(page_name) : std::string{};
    }

    std::vector<std::string> parts;
    lv_obj_t *curr = obj;

    while (curr) {
        lv_obj_t *p = lv_obj_get_parent(curr);
        if (!p) {
            // Reached the screen/page object
            const char *page_name = parent.pages.get_name(curr);
            if (page_name && *page_name) {
                parts.emplace_back(page_name);
            }
            break;
        }

        const char *name = lv_obj_get_name(curr);
        if (!name || !*name) {
            ESP_LOGW(TAG, "Cannot build identifier: object %p has no name", curr);
            return {};
        }

        if (name[0] == '.') {
            if (!name[1]) {
                return {};  // Reject bare "."
            }
            parts.emplace_back(name + 1);  // Push local basename
            curr = p;
        } else {
            parts.emplace_back(name);  // Push global name

            lv_obj_t *screen = lv_obj_get_screen(curr);
            if (screen) {
                const char *page_name = parent.pages.get_name(screen);
                if (page_name && *page_name) {
                    parts.emplace_back(page_name);
                }
            }
            break;  // Global name is unique on the page; no need to walk further up
        }
    }

    if (parts.empty()) {
        return {};
    }

    std::string result;
    for (auto it = parts.rbegin(); it != parts.rend(); ++it) {
        if (!result.empty()) {
            result.push_back('/');
        }
        result.append(*it);
    }

    return result;
}

/**
 * @brief Finds an object, deletes it if requested, or validates and creates it.
 *
 * Evaluates `skip` first, resolves an optional `parent` path via
 * `resolve_identifier()`, locates `name` relative to `parent_obj`, deletes the
 * object when `delete` is set, or creates it after syntax and availability checks.
 *
 * @param json JSON object describing the object directive and properties.
 * @param ctx Parse context holding `current_page` and used by the dispatch guard.
 * @return Pointer to the found or newly created `lv_obj_t`, or `nullptr` if skipped/deleted/invalid.
 */
lv_obj_t *HaspObjects::find_and_delete_or_create(JsonObjectConst json, HaspParseContext &ctx) const
{
    HASP_LOCK_GUARD(ctx, nullptr);

    /* Skip line detection */
    if (!json["skip"].isNull() && json["skip"].as<bool>())
        return nullptr;  // Skip this object directive

    // If a "page" field is present, attempt to resolve it and update the current page context
    if (!json["page"].isNull()) {
        if (const char *page_name = json["page"].as<const char *>()) {
            lv_obj_t *page_obj = parent.pages.getByName(page_name);
            if (page_obj) {
                ctx.current_page = page_obj;
                ESP_LOGI(TAG, "Page %s found, changing context", page_name);
            } else {
                ESP_LOGW(TAG, "Page %s does not exist", page_name);
            }
        } else {
            ESP_LOGW(TAG, "Invalid page name in JSON, skipping...");
            return nullptr;  // Invalid page name, skip this object
        }
    }

    /* Page is the default parent_obj */
    lv_obj_t *parent_obj = ctx.current_page;

    /* A custom parent was set (applies to delete, find, and create) */
    if (!json["parent"].isNull()) {
        const char *parentname = json["parent"].as<const char *>();
        parent_obj = resolve_identifier(parentname, ctx);
        if (!parent_obj) {
            ESP_LOGW(TAG, "Parent %s not found, skipping...", parentname ? parentname : "nullptr");
            return nullptr;  // Invalid parent, skip this object
        }
        ESP_LOGD(TAG, "Parent %s found", parentname);
    }

    const char *name = json["name"].as<const char *>();
    if (!name || !*name) {
        return nullptr;  // Invalid name, skip this object
    }

    lv_obj_t *obj = find(parent_obj, name);

    /* Delete object detection */
    if (!json["delete"].isNull() && json["delete"].as<bool>()) {
        if (obj) {
            lv_obj_delete(obj);
            ESP_LOGI(TAG, "Deleted object '%s'", name);
        } else {
            ESP_LOGW(TAG, "Object '%s' not found", name);
        }
        return nullptr;  // Deleted or not found, skip further processing
    }

    if (!obj) {
        if (!is_valid_base_name(name, false)) {
            ESP_LOGW(TAG, "Invalid object name: %s", name);
            return nullptr;  // Invalid name, skip this object
        }
        if (!name_is_available(parent_obj, name)) {
            ESP_LOGW(TAG, "Conflicting object name: %s", name);
            return nullptr;  // Name conflict, skip this object
        }
        const char *cls = json["class"].as<const char *>();
        ESP_LOGD(TAG, "Object %s not found, creating %s...", name, cls ? cls : "nullptr");
        obj = create(parent_obj, cls, name, ctx);
    } else {
        ESP_LOGI(TAG, "Object %s exists", name);
    }

    // if (obj) {
    //     ESP_LOGD(TAG, "- ID: %s", get_identifier(obj).c_str());
    // }
    return obj;
}

#if LV_USE_OBJ_PROPERTY
bool HaspObjects::reset_property(lv_obj_t *obj, const char *name, lv_part_t part, lv_state_t state)
{
    const lv_prop_id_t prop_id = get_property_id(obj, name);  // checks validity of obj and name too
    if (prop_id == LV_PROPERTY_ID_INVALID) {
        return false;
    }

    const uint32_t prop_index = static_cast<uint32_t>(LV_PROPERTY_ID_INDEX(prop_id));
    if (prop_index <= static_cast<uint32_t>(LV_PROPERTY_STYLE_START) ||
        prop_index >= static_cast<uint32_t>(LV_PROPERTY_ID_START)) {
        ESP_LOGW(TAG, "Property 0x%08" PRIX32 " is not a style prop (index 0x%04" PRIX32 ")", prop_id, prop_index);
        return false;
    }

    const lv_style_selector_t selector =
        static_cast<lv_style_selector_t>(static_cast<uint32_t>(part) | static_cast<uint32_t>(state));
    const lv_style_prop_t style_prop = static_cast<lv_style_prop_t>(prop_index);

    bool removed = lv_obj_remove_local_style_prop(obj, style_prop, selector);
    ESP_LOGD(TAG, "  - (0x%08" PRIX32 ") %s reset = %s", prop_id, name, removed ? "true" : "false");
    return true;
}

static inline bool decode_boolean(JsonVariantConst value, lv_property_t &prop)
{
    if (value.is<bool>()) {
        prop.enable = value.as<bool>();
    } else if (value.is<int32_t>()) {
        prop.enable = (value.as<int32_t>() != 0);
    } else {
        return false;
    }
    return true;
}

// Returns true if `prop.id` was found in `table`, storing decode success/failure in `result`.
static bool try_decode_mapping(const HaspProperties::Mapping *items,
    size_t count,
    lv_property_t &prop,
    JsonVariantConst value,
    const char *name,
    bool &result)
{
    const HaspProperties::Mapping *mapping = HaspProperties::find_mapping(items, count, prop.id);
    if (mapping == nullptr) {
        return false;
    }

    result = (mapping->decode != nullptr) && mapping->decode(prop, value, name);
    return true;
}

bool HaspObjects::json_to_property(lv_obj_t *obj,
    const char *name,
    JsonVariantConst value,
    lv_part_t part,
    lv_state_t state,
    lv_property_t &prop,
    HaspParseContext &ctx)
{
    if (!obj || !name || !*name) {
        return false;
    }

    if (strcmp(name, "clean") == 0) {
        if (value.as<bool>()) {
            lv_obj_clean(obj);
        }
        return false;
    }

    const lv_prop_id_t prop_id = get_property_id(obj, name);
    if (prop_id == LV_PROPERTY_ID_INVALID) {
        ESP_LOGI(TAG, "Property %s invalid", name);
        return false;
    }

    // Initialize the 3 common fields up front; each branch writes its value and
    // any 2-word field (point, arg1/arg2) overwrites the selector 32-bit slot.
    prop.id = prop_id;
    prop.num_u = 0U;
    prop.selector = static_cast<uint32_t>(part) | static_cast<uint32_t>(state);
    // Overwrite the field which holds the actual value below

    // Coordinates that allow lv_pct() and/or LV_SIZE_CONTENT
    switch (prop_id) {
        case LV_PROPERTY_OBJ_X:
        case LV_PROPERTY_OBJ_Y:
        case LV_PROPERTY_OBJ_W:
        case LV_PROPERTY_OBJ_H:
        case LV_PROPERTY_OBJ_CONTENT_WIDTH:
        case LV_PROPERTY_OBJ_CONTENT_HEIGHT: {
            // if (type != LV_PROPERTY_TYPE_INT)
            // {
            //     ESP_LOGW(TAG, "Invalid property type for coordinate: %s", name);
            //     return false;
            // }

            if (value.is<int64_t>()) {
                // Plain pixel coordinate
                const int64_t num = value.as<int64_t>();

                if (num < LV_COORD_MIN || num > LV_COORD_MAX) {
                    ESP_LOGW(TAG, "Coordinate out of range: %lld", (long long)num);
                    return false;
                }

                prop.num = static_cast<int32_t>(num);
                ESP_LOGD(TAG, "  # (0x%08" PRIX32 ") %s = %d", prop_id, name, prop.num);
                return true;
            }
            if (value.is<const char *>()) {
                // Percentage coordinate, e.g. "80%"
                const char *str = value.as<const char *>();

                // Content sizing
                if (strcmp(str, "content") == 0) {
                    if (prop_id != LV_PROPERTY_OBJ_W && prop_id != LV_PROPERTY_OBJ_H &&
                        prop_id != LV_PROPERTY_OBJ_CONTENT_WIDTH && prop_id != LV_PROPERTY_OBJ_CONTENT_HEIGHT) {
                        ESP_LOGW(TAG, "Content sizing not supported for %s", name);
                        return false;
                    }
                    prop.num = LV_SIZE_CONTENT;
                    ESP_LOGD(TAG, "  # (0x%08" PRIX32 ") %s = content", prop_id, name);
                    return true;
                }

                // String Percentages
                size_t len = strlen(str);
                if (len < 2 || str[len - 1] != '%') {
                    ESP_LOGW(TAG, "Invalid coordinate: %s", str);
                    return false;
                }

                char *end;
                errno = 0;  // Reset previous error
                const long num = strtol(str, &end, 10);
                if (errno == ERANGE || end != str + len - 1 || num < -LV_PCT_POS_MAX || num > LV_PCT_POS_MAX) {
                    ESP_LOGW(TAG, "Percentage out of range: %s", str);
                    return false;
                }

                prop.num = LV_PCT(static_cast<int32_t>(num));
                ESP_LOGD(TAG, "  # (0x%08" PRIX32 ") %s = %d%%", prop_id, name, LV_COORD_GET_PCT(prop.num));
                return true;
            }

            ESP_LOGW(TAG, "Unsupported coordinate value: %s", name);
            return false;
        }
        default:
            break;
    }

    // lv_prop_id_t prop_index = LV_PROPERTY_ID_INDEX(prop_id);
    lv_prop_id_t prop_type = HASP_PROPERTY_ID_TYPE(prop_id);
    // lv_prop_id_t prop_type2 = HASP_PROPERTY_ID_TYPE2(prop_id);
    // ESP_LOGI(TAG, "Property %s has type %d and index %d", name, type, index);

    // The value type is encoded in the upper bits of the property ID.
    switch (prop_type) {
        case LV_PROPERTY_TYPE_INT: {
            bool result = false;

            if (try_decode_mapping(HaspCoords::property_handlers,
                    HaspCoords::property_handler_count,
                    prop,
                    value,
                    name,
                    result)) {
                return result;
            }

            if (try_decode_mapping(HaspEnums::property_handlers,
                    HaspEnums::property_handler_count,
                    prop,
                    value,
                    name,
                    result)) {
                return result;
            }

            if (!value.is<int32_t>()) {
                ESP_LOGW(TAG, "Property not int");
                return false;
            }
            prop.num = value.as<int32_t>();
            ESP_LOGD(TAG, "  * (0x%08" PRIX32 ") %s = %d", prop_id, name, prop.num);
            return true;
        }

        case LV_PROPERTY_TYPE_BOOL:
            if (decode_boolean(value, prop)) {
                ESP_LOGD(TAG, "  * (0x%08" PRIX32 ") %s = %s", prop_id, name, prop.enable ? "true" : "false");
                return true;
            }
            ESP_LOGW(TAG, "Property not bool");
            return false;

        case LV_PROPERTY_TYPE_PRECISE:
            if (!value.is<float>() && !value.is<int32_t>()) {
                ESP_LOGW(TAG, "Property not precise");
                return false;
            }
            prop.precise = value.as<float>();
            ESP_LOGD(TAG, "  * (0x%08" PRIX32 ") %s = %f", prop_id, name, prop.precise);
            return true;

        case LV_PROPERTY_TYPE_COLOR:
            // if (!parent.colors.fromJson(value, prop.color)) {
            //     ESP_LOGW(TAG, "Property value is not a valid color string");
            //     return false;
            // }
            if (HaspColors::decode_color(prop, value, name)) {
            }
            ESP_LOGD(TAG,
                "  * (0x%08" PRIX32 ") %s = #%02X%02X%02X",
                prop_id,
                name,
                prop.color.red,
                prop.color.green,
                prop.color.blue);
            return true;

        case LV_PROPERTY_TYPE_POINT: {
            const JsonVariantConst x = value["x"];
            const JsonVariantConst y = value["y"];
            if (!x.is<int32_t>() || !y.is<int32_t>()) {
                ESP_LOGW(TAG, "Property not point with x and y");
                return false;
            }
            prop.point.x = x.as<int32_t>();
            prop.point.y = y.as<int32_t>();
            return true;
        }

        case LV_PROPERTY_TYPE_TEXT: {
            if (!value.is<const char *>()) {
                ESP_LOGW(TAG, "Property not text");
                return false;
            }
            const char *str = value.as<const char *>();
            prop.ptr = str;
            ESP_LOGD(TAG, "  * (0x%08" PRIX32 ") %s = %s", prop_id, name, str);
            return true;
        }
        case LV_PROPERTY_TYPE_OBJ: {
            if (!value.is<const char *>()) {
                ESP_LOGW(TAG, "Property not text");
                return false;
            }
            const char *obj_name = value.as<const char *>();
            prop.ptr = resolve_identifier(obj_name, ctx);
            if (!prop.ptr) {
                ESP_LOGW(TAG, "Object %s not found", obj_name);
                return false;
            }
            ESP_LOGI(TAG, "  * (0x%08" PRIX32 ") %s = %s", prop_id, name, obj_name);
            return true;
        }
        case LV_PROPERTY_TYPE_FONT: {
            if (!value.is<const char *>()) {
                ESP_LOGW(TAG, "Property not text");
                return false;
            }
            const char *font_name = value.as<const char *>();
            prop.ptr = parent.fonts.getByName(font_name);
            if (!prop.ptr) {
                ESP_LOGW(TAG, "Font %s not found", font_name);
                return false;
            }
            ESP_LOGI(TAG, "  * (0x%08" PRIX32 ") %s = %s", prop_id, name, font_name);
            return true;
        }
        case LV_PROPERTY_TYPE_POINTER:
        case LV_PROPERTY_TYPE_IMGSRC:
        case LV_PROPERTY_TYPE_DISPLAY:
            // TODO: resolve pointer-valued properties (image sources, text, ...)
            return false;
        default:
            ESP_LOGI(TAG, "Unknown property type for %s", name);
            return false;
    }
}
#endif  // LV_USE_OBJ_PROPERTY

bool HaspObjects::property_to_json(lv_obj_t *obj, const char *property, JsonVariant output)
{
    if (!obj || output.isUnbound())
        return false;
#if !LV_USE_OBJ_PROPERTY
    (void)property;
    return false;
#else
    lv_prop_id_t id = lv_obj_property_get_id(obj, property);
    if (id == LV_PROPERTY_ID_INVALID)
        return false;

    const lv_property_t prop = lv_obj_get_property(obj, id);
    if (prop.id == LV_PROPERTY_ID_INVALID)
        return false;

    switch (HASP_PROPERTY_ID_TYPE(id)) {
        case LV_PROPERTY_TYPE_INT:
            output.set(prop.num);
            break;
        case LV_PROPERTY_TYPE_BOOL:
            output.set(prop.enable);
            break;
        case LV_PROPERTY_TYPE_PRECISE:
            output.set(prop.precise);
            break;
        case LV_PROPERTY_TYPE_COLOR: {
            char hex[9];
            snprintf(hex,
                sizeof(hex),
                "#%02X%02X%02X",
                (unsigned)prop.color.red,
                (unsigned)prop.color.green,
                (unsigned)prop.color.blue);
            output.set(hex);
            break;
        }
        case LV_PROPERTY_TYPE_POINT: {
            JsonObject point = output.to<JsonObject>();
            point["x"] = prop.point.x;
            point["y"] = prop.point.y;
            break;
        }
        case LV_PROPERTY_TYPE_TEXT:
            output.set(prop.ptr ? (const char *)prop.ptr : "");
            break;

        default:
            return false;
    }

    return true;
#endif  // LV_USE_OBJ_PROPERTY
}

const char *HaspObjects::getAction(lv_obj_t *obj)
{
    // Implementation for getting action
    return nullptr;  // Placeholder return value
}

const char *HaspObjects::getTag(lv_obj_t *obj)
{
    // Implementation for getting tag
    return nullptr;  // Placeholder return value
}

const char *HaspObjects::getSwipe(lv_obj_t *obj)
{
    // Implementation for getting swipe
    return nullptr;  // Placeholder return value
}
