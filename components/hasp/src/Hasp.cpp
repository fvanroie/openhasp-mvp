#include "Hasp.hpp"
#include "lvgl.h"
#include <ArduinoJson.h>

#include <stdio.h>
#include <stdlib.h>

#include "esp_log.h"

static const char *TAG = "HASP";

#define HASP_PROPERTY_ID_TYPE2(id) (((id) >> LV_PROPERTY_TYPE2_SHIFT) & 0x0F)
#define HASP_PROPERTY_ID_TYPE2(id) (((id) >> LV_PROPERTY_TYPE2_SHIFT) & 0x0F)

Hasp::Hasp() : fonts(*this), objects(*this), pages(*this), styles(*this), parser(*this)
{}

void Hasp::test_property_ids()
{
    lv_obj_t *slider = lv_slider_create(lv_screen_active());
    lv_obj_t *animimage = lv_animimg_create(lv_screen_active());
    lv_obj_t *roller = lv_roller_create(lv_screen_active());

    lv_prop_id_t ids[] = { lv_obj_property_get_id(slider, "value"),
        lv_obj_property_get_id(slider, "left_value"),
        lv_obj_property_get_id(slider, "range"),
        lv_obj_property_get_id(animimage, "src"),
        lv_obj_property_get_id(roller, "options"),
        lv_obj_property_get_id(roller, "selected") };

    for (size_t i = 0; i < sizeof(ids) / sizeof(ids[0]); i++) {
        lv_prop_id_t id = ids[i];

        printf("ID: 0x%08X\n", (unsigned int)id);
        printf("TYPE: %u\n", (unsigned int)LV_PROPERTY_ID_TYPE(id));
        printf("TYPE2: %u\n", (unsigned int)LV_PROPERTY_ID_TYPE2(id));
        printf("INDEX: 0x%07X\n", (unsigned int)LV_PROPERTY_ID_INDEX(id));
        printf("INDEX24: 0x%06X\n", (unsigned int)(id & 0x00FFFFFF));
    }
}

void Hasp::init()
{
    lv_display_t *display = lv_display_get_default();
    lv_theme_t *th = lv_theme_default_init(display, /* Use DPI, size, etc. from this display */
        lv_palette_main(LV_PALETTE_BLUE),           /* Primary and secondary palette */
        lv_palette_main(LV_PALETTE_CYAN),
        true,             /* Dark theme?  False = light theme. */
        LV_FONT_DEFAULT); /* Default font for the theme */

    lv_display_set_theme(display, th); /* Assign theme to display */

    fonts.init();   // first so that styles can reference fonts
    styles.init();  // second so that pages can reference styles
    // themes.init();   // third so that themes can reference styles
    pages.init();    // fourth so that the current page can be set and uses the default theme
    objects.init();  // last so that objects can be created and referenced by name
    parser.init(QUEUE_LENGTH);
    events.init();  // event translation state; dispatches through the parser queue at runtime

    backlight.init("lcd_brightness");  // first so that idle can reference the backlight
    idle.init(display, nullptr);       // last so that idle can reference the backlight
    // test_property_ids(); // for GitHub issue

    ESP_LOGI(TAG, "HASP initialized");
}

lv_obj_t *Hasp::current_page()
{
    // Return the active screen
    return lv_screen_active();
}

lv_obj_t *Hasp::find_object(const char *name)
{
    if (!name)
        return nullptr;

    // Search in current page
    lv_obj_t *page = current_page();
    if (!page)
        return nullptr;

#if LV_USE_OBJ_NAME
    // LVGL 9.6 also supports path lookups like "page1/btn1/label1"
    if (strchr(name, '/'))
        return lv_obj_get_child_by_name(page, name);
    return lv_obj_find_by_name(page, name);
#else
    // CONFIG_LV_USE_OBJ_NAME is disabled, so widgets have no name to look up.
    (void)name;
    return nullptr;
#endif
}

bool Hasp::set(const char *object, const char *property, JsonVariantConst value)
{
    if (!object || !property)
        return false;

    lv_obj_t *obj = find_object(object);
    if (!obj)
        return false;

#if LV_USE_OBJ_PROPERTY
    // lv_property_t prop = {};
    // if (!objects.json_to_property(obj, property, value, LV_PART_MAIN, LV_STATE_DEFAULT, &prop))
    //     return false;

    // return lv_obj_set_property(obj, &prop) == LV_RESULT_OK;
    return false;
#else
    // CONFIG_LV_USE_OBJ_PROPERTY is disabled: properties cannot be set by name.
    (void)obj;
    (void)value;
    return false;
#endif
}

bool Hasp::get(const char *object, const char *property, JsonVariant output)
{
    if (!object || !property || output.isUnbound())
        return false;

    lv_obj_t *obj = find_object(object);
    if (!obj)
        return false;

    return objects.format_property(obj, property, output);
}

bool Hasp::parse_json_variant(const char *topic, JsonVariantConst json, HaspParseContext &ctx)
{
    if (json.is<JsonObjectConst>()) {
        return parse_json_object(topic, json.as<JsonObjectConst>(), ctx);
    }

    if (json.is<JsonArrayConst>()) {
        return parse_json_array(topic, json.as<JsonArrayConst>(), ctx);
    }

    if (json.is<const char *>()) {
        ESP_LOGW(TAG, "JSON variant is a string, parsing as string: '%s'", json.as<const char *>());
        return parse_json_string(topic, json.as<const char *>(), ctx);
    }

    ESP_LOGW(TAG, "JSON variant is not an object, array, or string");
    return false;
}

bool Hasp::parse_json_object(const char *topic, JsonObjectConst json, HaspParseContext &ctx)
{
    (void)topic;

    if (json["skip"].as<bool>()) {
        return true;
    }

    const char *cls = json["class"] | "";
    if (*cls == '\0') {
        ESP_LOGW(TAG, "JSON object has no class property");
        return false;
    }

    if (strcmp(cls, "page") == 0) {
        return pages.parse(json, ctx);
    }

    if (strcmp(cls, "font") == 0) {
        return fonts.parse(json, ctx);
    }

    if (strcmp(cls, "style") == 0) {
        return styles.parse(json, ctx);
    }

    if (strcmp(cls, "style_transition") == 0) {
        return false;  // styles.parse_transition(json, ctx);
    }

    return objects.parse(json, ctx);
}

bool Hasp::parse_json_array(const char *topic, JsonArrayConst json, HaspParseContext &ctx)
{
    for (JsonVariantConst item : json) {
        if (item.is<const char *>()) {
            parse_json_string(topic, item.as<const char *>(), ctx);
        }
    }
    return true;
}

bool Hasp::parse_json_string(const char *topic, const char *value, HaspParseContext &ctx)
{
    // Treat it as a command line
    return true;
}

/* JsonL processing */

/**
 * @brief Parses one or more JSONL records from a message buffer.
 * @param topic Optional topic or command route associated with the payload.
 * @param value Pointer to the payload buffer (may be `nullptr` if empty).
 * @param value_len Payload byte count.
 * @param context Parse context passed to `parse_json_variant()` for each record.
 */
void Hasp::from_jsonl_str(const char *topic, const char *value, size_t value_len, HaspParseContext &ctx)
{
    JsonDocument doc;
    HaspMessageReader reader(value, value_len);
    DeserializationError error;

    size_t last_position = 0;
    size_t parsed = 0;

    while (reader.remaining() > 0) {
        doc.clear();

        const size_t start = reader.position();
        error = deserializeJson(doc, reader);
        const size_t end = reader.position();

        if (error == DeserializationError::Ok) {
            parsed++;
            last_position = end;

            JsonVariantConst json = doc.as<JsonVariantConst>();
            if (!parse_json_variant(topic, json, ctx)) {
                ESP_LOGW(TAG, "Failed to parse JSON variant at record %u", static_cast<unsigned>(parsed));
            }
        } else if (error == DeserializationError::EmptyInput) {
            last_position = end;
            break;
        } else {
            const int snippet_len = (end >= start) ? static_cast<int>(end - start) : 0;
            const char *snippet = (value && start < value_len) ? (value + start) : "";
            ESP_LOGE(TAG,
                "JSONL parse error at record %u, byte %u: %s. Input: '%.*s'",
                static_cast<unsigned>(parsed + 1),
                static_cast<unsigned>(start),
                error.c_str(),
                snippet_len,
                snippet);
            break;
        }
    }

    if (last_position < reader.length()) {
        ESP_LOGW(TAG,
            "JSONL stopped at byte %u/%u (%u bytes unparsed)",
            static_cast<unsigned>(last_position),
            static_cast<unsigned>(reader.length()),
            static_cast<unsigned>(reader.length() - last_position));
    }
}

void Hasp::from_lvfs_file(const char *topic, const char *path, HaspParseContext &ctx) {};

/* Queue processing */

/**
 * @brief Enqueues an already constructed `HaspMessage` into the FreeRTOS dispatch queue.
 *
 * Transfers buffer ownership to the queue/consumer on success; if enqueue fails or
 * `message_queue` is uninitialized, releases any owned buffers on `msg` immediately.
 *
 * @param msg Message to enqueue (may contain owned or non-owned topic/payload pointers).
 * @return `true` if queued, `false` if queueing failed.
 */
bool Hasp::enqueue(HaspMessage &msg)
{
    return parser.enqueue(msg);
}

/*
void Hasp::topic(const char *topic, const char *value, int value_len)
{
    lv_property_t prop = {};

    JsonDocument doc;
    // Gebruik de globale functie deserializeJson
    DeserializationError error = deserializeJson(doc, value, value_len);

    if (error)
    {
        ESP_LOGE(TAG, "JSON deserialization failed: %s", error.c_str());
        return;
    }

    JsonObject json = doc.as<JsonObject>();
    if (!json["skip"].isNull() && json["skip"].as<bool>())
        return;

    // Converteer het document naar een JsonObject om te kunnen itereren
    lv_part_t part = LV_PART_MAIN;
    lv_state_t state = LV_STATE_DEFAULT;
    lv_obj_t *obj = objects.parseFromJson(current_page(), json);
    if (!obj)
    {
        ESP_LOGW(TAG, "Object not found or could not be created");
        return;
    }

    for (JsonPair keyValue : json)
    {
        if (!objects.json_to_property(obj, keyValue.key().c_str(), keyValue.value(), part, state, &prop))
        {
            return;
        }
        lv_obj_set_property(obj, &prop);
    }
} */

// Global instance
Hasp hasp;