#pragma once

#include "lvgl.h"
#include <ArduinoJson.h>
#include <string.h>
#include <unordered_map>

#include "utils/HaspParseContext.hpp"

class Hasp;        // Forward declaration of the Hasp class
class HaspParser;  // Forward declaration

class HaspStyles {
  public:
    explicit HaspStyles(Hasp &parent);

    void init();
    bool parse(JsonObjectConst json, HaspParseContext &ctx)
    {
        return false;
    };

    lv_style_t *getByName(const char *name) const;
    const char *get_name(lv_style_t *style) const;

    bool add(const char *name, lv_style_t *style);
    bool remove(const char *name);

  private:
    Hasp &parent;
    friend class HaspParser;

    // Named style registry: name -> externally managed lv_style_t instance.
    // The registry references styles, it does not own them.
    std::unordered_map<std::string, lv_style_t *> styles;
};