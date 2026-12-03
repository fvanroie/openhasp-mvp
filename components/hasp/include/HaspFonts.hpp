
#pragma once

#include "lvgl.h"
#include <ArduinoJson.h>
#include <memory>
#include <string>
#include <unordered_map>

#include "utils/HaspParseContext.hpp"

class Hasp;
class HaspParser;  // Forward declaration

/* files represent registered font sources, not necessarily currently loaded files.
This distinguishes between a registered source that is temporarily unloaded and a
source that has actually been removed.
*/
struct HaspFontFile
{
    std::string path;

    uint8_t *buffer = nullptr;
    uint32_t buffer_size = 0;

    bool use_psram = false;
    bool loaded = false;
};

/* A stable font handle that is shared with styles and objects.
The opaque dynamic font is owned by the handle but never shared. */
struct HaspFontHandle
{
    // lv_font_t font{};              // Stable LVGL pointer
    lv_font_t *font;                // Stable LVGL pointer, non const for Tiny TTF resize
    lv_font_t *resource = nullptr;  // Actual font resource

    HaspFontFile *file = nullptr;

    uint32_t font_size = 0;
    bool active = false;
};

class HaspFonts {
  public:
    explicit HaspFonts(Hasp &parent);

    const lv_font_t *getByName(const char *name) const;
    const char *get_name(const lv_font_t *font) const;

    void init();
    bool parse(JsonObjectConst json, HaspParseContext &ctx);

    bool is_font_file_in_use(const std::string &path) const;
    bool unload_fonts(const std::string &path);
    bool reload_fonts(const std::string &path);
    bool remove_font_file(const std::string &path);

  private:
    friend class HaspParser;
    Hasp &parent;

    void deactivate_font(HaspFontHandle &handle);
    void activate_font(HaspFontHandle &handle);
    lv_font_t *create_font_resource(const HaspFontFile &file, uint32_t size);
    void destroy_font_resource(lv_font_t *font, const HaspFontFile &file);

    std::unordered_map<std::string, HaspFontFile> files;
    std::unordered_map<std::string, std::unique_ptr<HaspFontHandle>> fonts;
    std::unordered_map<std::string, const lv_font_t *> builtin_fonts;
};
