#pragma once

#include "lvgl.h"
#include <ArduinoJson.h>
#include <string.h>
#include <unordered_map>

#include "utils/HaspParseContext.hpp"

class Hasp;        // Forward declaration of the Hasp class
class HaspParser;  // Forward declaration

class HaspPages {
  public:
    explicit HaspPages(Hasp &parent);

    void init();
    bool parse(JsonObjectConst json, HaspParseContext &ctx)
    {
        return false;
    };

    lv_obj_t *getByName(const char *name) const;
    const char *get_name(lv_obj_t *page) const;

    bool add(const char *name, lv_obj_t *page);
    bool remove(const char *name);

    bool load(const char *name);
    bool unload(const char *name);
    bool navigate(const char *name);

    bool load_next();
    bool load_previous();

  private:
    Hasp &parent;
    friend class HaspParser;

    bool new_page(const char *name, const char *title);

    // Page registry: name -> page (screen) object.
    std::unordered_map<std::string, lv_obj_t *> pages;
};