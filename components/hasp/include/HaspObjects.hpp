#pragma once

#include "lvgl.h"
#include <ArduinoJson.h>
#include <string.h>
#include <unordered_map>

#include "utils/HaspParseContext.hpp"

class Hasp;        // Forward declaration of the Hasp class
class HaspParser;  // Forward declaration

class HaspObjects {
  public:
    explicit HaspObjects(Hasp &parent);

    void init();
    bool parse(JsonObjectConst json, HaspParseContext &ctx);

    lv_obj_t *find(lv_obj_t *parent_obj, const char *name) const;
    const char *get_name(lv_obj_t *obj) const;
    bool is_valid_base_name(const char *name, bool is_pagename) const;

    lv_obj_t *resolve_identifier(const char *identifier, HaspParseContext &ctx) const;
    std::string get_identifier(lv_obj_t *obj) const;

    lv_obj_t *create(lv_obj_t *parent, const char *cls, const char *name, HaspParseContext &ctx) const;
    lv_obj_t *find_and_delete_or_create(JsonObjectConst json, HaspParseContext &ctx) const;

#if LV_USE_OBJ_PROPERTY
    lv_prop_id_t get_property_id(lv_obj_t *obj, const char *name);
    bool reset_property(lv_obj_t *obj, const char *name, lv_part_t part, lv_state_t state);
    bool json_to_property(lv_obj_t *obj,
        const char *name,
        JsonVariantConst value,
        lv_part_t part,
        lv_state_t state,
        lv_property_t &prop,
        HaspParseContext &ctx);
#endif

    bool property_to_json(lv_obj_t *obj, const char *property, JsonVariant output);

    const char *getAction(lv_obj_t *obj);
    const char *getTag(lv_obj_t *obj);
    const char *getSwipe(lv_obj_t *obj);

  private:
    friend class HaspParser;
    Hasp &parent;

    bool name_is_available(lv_obj_t *parent_obj, const char *name) const;
};
