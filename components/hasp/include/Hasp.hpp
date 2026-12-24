#pragma once
#include "lvgl.h"
#include <ArduinoJson.h>
#include <string.h>

#include "HaspFonts.hpp"
#include "HaspObjects.hpp"
#include "HaspPages.hpp"
#include "HaspParser.hpp"
#include "HaspStyles.hpp"

#include "HaspBacklight.hpp"
#include "HaspEvents.hpp"
#include "HaspIdle.hpp"

#include "utils/HaspParseContext.hpp"

#include "utils/HaspMessage.hpp"
#include "utils/HaspMessageReader.hpp"
#include "utils/HaspMessageWriter.hpp"

#define HASP_PROPERTY_ID_TYPE(id) (LV_PROPERTY_ID_TYPE(id) & 0x0F)
#define HASP_PROPERTY_ID_TYPE2(id) (((id) >> LV_PROPERTY_TYPE2_SHIFT) & 0x0F)
#define HASP_PROPERTY_ID_INDEX(id) ((id) & 0x00FFFFFF)

class HaspParser;  // Forward declaration

class Hasp {
  public:
    Hasp();  // Constructor

    void init();

    // Current page
    lv_obj_t *current_page();

    // Object lookup
    lv_obj_t *find_object(const char *name);

    // Property operations
    bool set(const char *object, const char *property, JsonVariantConst value);

    bool get(const char *object, const char *property, JsonVariant output);

    // Conversion from JSONL string to JsonVariantConst before parsing
    void from_jsonl_str(const char *topic, const char *value, size_t value_len, HaspParseContext &ctx);
    void from_lvfs_file(const char *topic, const char *path, HaspParseContext &ctx);

    // Parse JSON variant and dispatch to appropriate handler
    bool parse_json_variant(const char *topic, JsonVariantConst json, HaspParseContext &ctx);
    bool parse_json_object(const char *topic, JsonObjectConst json, HaspParseContext &ctx);
    bool parse_json_array(const char *topic, JsonArrayConst json, HaspParseContext &ctx);
    bool parse_json_string(const char *topic, const char *value, HaspParseContext &ctx);

    HaspFonts fonts;
    HaspObjects objects;
    HaspPages pages;
    HaspStyles styles;
    HaspParser parser;

    HaspBacklight backlight{ *this };
    HaspIdle idle{ *this, backlight };
    HaspEvents events{ *this };

    bool enqueue(HaspMessage &msg);

  private:
    friend class HaspParser;

    // struct HaspMessage
    // {
    //     char *topic;
    //     char *payload;
    //     size_t payload_len;
    // };

    static constexpr uint32_t QUEUE_LENGTH = 32;
    static constexpr uint32_t TIMER_PERIOD_MS = 10;
    static constexpr uint32_t MAX_MESSAGES_PER_TICK = 2;

    // QueueHandle_t message_queue = nullptr;
    // lv_timer_t *message_timer = nullptr;

    // static void timer_callback(lv_timer_t *timer);

    // void process_messages(uint32_t max_messages);
    // void free_message(HaspMessage &msg);

    // Conversion

    void test_property_ids();
};

// Global instance
extern Hasp hasp;