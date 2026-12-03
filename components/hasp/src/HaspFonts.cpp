#include "esp_log.h"
#include "lvgl.h"
#include <vector>

#include "Hasp.hpp"
#include "HaspFonts.hpp"
#include "utils/HaspParseContext.hpp"

static const char *TAG = "FONT";

HaspFonts::HaspFonts(Hasp &parent) : parent(parent)
{}

static lv_font_t *test_freetype_font(lv_font_info_t *font_info)
{
#if LV_USE_FREETYPE
    lv_font_t *font = lv_freetype_font_create_with_info(font_info);
    if (font == NULL) {
        ESP_LOGE(TAG, "FreeType failed to load %s", font_info->name);
    }
    return font;
#else
    return nullptr;
#endif
}

static lv_font_t *test_tinyttf_font(lv_font_info_t *font_info)
{
    lv_font_t *font = lv_tiny_ttf_create_file(font_info->name, font_info->size);
    if (font == NULL) {
        ESP_LOGE(TAG, "Tiny TTF failed to load %s", font_info->name);
    }
    return font;
}

bool HaspFonts::parse(JsonObjectConst json, HaspParseContext &ctx)
{
    HASP_LOCK_GUARD(ctx, false);

    if (json.isNull())
        return false;

    const char *path = json["path"] | "";
    const char *name = json["name"] | "";
    uint32_t size = json["size"] | 0;

    if (!path || !path[0]) {
        ESP_LOGE(TAG, "Missing font path");
        return false;
    }

    if (!name || !name[0]) {
        ESP_LOGE(TAG, "Missing font name");
        return false;
    }

    size_t len = strlen(path);
    bool is_bin = len >= 4 && strcasecmp(path + len - 4, ".bin") == 0;

    if (!is_bin && size < 8) {
        ESP_LOGE(TAG, "Invalid font size (%lu) for %s", (unsigned long)size, path);
        return false;
    }

    auto it = fonts.find(name);
    if (it != fonts.end()) {
        if (!is_bin && it->second->font_size != size) {
            lv_tiny_ttf_set_size(it->second->font, size);
            it->second->font_size = size;
            lv_obj_report_style_change(NULL);
            ESP_LOGI(TAG, "Font %s resized to: %d", name, size);
            return true;
        }
        ESP_LOGW(TAG, "Font already registered: %s", name);
        return true;  // it's already loaded
    }

    // Register or find the source file.
    auto file_result = files.try_emplace(path);
    auto file_it = file_result.first;
    bool new_file = file_result.second;

    HaspFontFile &file = file_it->second;

    if (new_file) {
        file.path = path;
    }

    // Allocate the permanent handle.
    auto handle = std::make_unique<HaspFontHandle>();

    handle->file = &file;
    handle->font_size = size;

    // Create actual font resource.
    handle->resource = create_font_resource(file, size);

    if (!handle->resource) {
        ESP_LOGE(TAG, "Failed to create font: %s", name);

        if (new_file)
            files.erase(file_it);

        return false;
    }

    // Keep resource pointer for rollback.
    lv_font_t *resource = handle->resource;

    // Register stable handle.
    auto result = fonts.try_emplace(name, std::move(handle));

    if (!result.second) {
        destroy_font_resource(resource, file);
        return false;
    }

    // Activate permanent LVGL font pointer.
    activate_font(*result.first->second);

    // Mark source as loaded.
    file.loaded = true;

    ESP_LOGI(TAG, "Registered font '%s' from %s (size %lu)", name, path, (unsigned long)size);

    return true;
}

void HaspFonts::init()
{
    // Register only the built-in fonts that are actually compiled into LVGL.
    // Each symbol is gated by its own LV_FONT_xxx option, so unguarded
    // references would fail to link when a font is disabled.
    builtin_fonts = {
    // ---- Normal fonts (ASCII + degree + bullet + built-in symbols) ----
#if LV_FONT_MONTSERRAT_12
        { "montserrat_12", &lv_font_montserrat_12 },
#endif
#if LV_FONT_MONTSERRAT_14
        { "montserrat_14", &lv_font_montserrat_14 },
#endif
#if LV_FONT_MONTSERRAT_16
        { "montserrat_16", &lv_font_montserrat_16 },
#endif
#if LV_FONT_MONTSERRAT_18
        { "montserrat_18", &lv_font_montserrat_18 },
#endif
#if LV_FONT_MONTSERRAT_20
        { "montserrat_20", &lv_font_montserrat_20 },
#endif
#if LV_FONT_MONTSERRAT_22
        { "montserrat_22", &lv_font_montserrat_22 },
#endif
#if LV_FONT_MONTSERRAT_24
        { "montserrat_24", &lv_font_montserrat_24 },
#endif
#if LV_FONT_MONTSERRAT_26
        { "montserrat_26", &lv_font_montserrat_26 },
#endif
#if LV_FONT_MONTSERRAT_28
        { "montserrat_28", &lv_font_montserrat_28 },
#endif
#if LV_FONT_MONTSERRAT_30
        { "montserrat_30", &lv_font_montserrat_30 },
#endif
#if LV_FONT_MONTSERRAT_32
        { "montserrat_32", &lv_font_montserrat_32 },
#endif
#if LV_FONT_MONTSERRAT_34
        { "montserrat_34", &lv_font_montserrat_34 },
#endif
#if LV_FONT_MONTSERRAT_36
        { "montserrat_36", &lv_font_montserrat_36 },
#endif
#if LV_FONT_MONTSERRAT_38
        { "montserrat_38", &lv_font_montserrat_38 },
#endif
#if LV_FONT_MONTSERRAT_40
        { "montserrat_40", &lv_font_montserrat_40 },
#endif
#if LV_FONT_MONTSERRAT_42
        { "montserrat_42", &lv_font_montserrat_42 },
#endif
#if LV_FONT_MONTSERRAT_44
        { "montserrat_44", &lv_font_montserrat_44 },
#endif
#if LV_FONT_MONTSERRAT_46
        { "montserrat_46", &lv_font_montserrat_46 },
#endif
#if LV_FONT_MONTSERRAT_48
        { "montserrat_48", &lv_font_montserrat_48 },
#endif

    // ---- Special fonts ----
#if LV_FONT_MONTSERRAT_28_COMPRESSED
        { "montserrat_28_compressed", &lv_font_montserrat_28_compressed },
#endif
#if LV_FONT_DEJAVU_16_PERSIAN_HEBREW
        { "dejavu_16_persian_hebrew", &lv_font_dejavu_16_persian_hebrew },
#endif
#if LV_FONT_SOURCE_HAN_SANS_SC_16_CJK
        { "source_han_sans_sc_16_cjk", &lv_font_source_han_sans_sc_16_cjk },
#endif
#if LV_FONT_UNSCII_8
        { "unscii_8", &lv_font_unscii_8 },
#endif
#if LV_FONT_UNSCII_16
        { "unscii_16", &lv_font_unscii_16 },
#endif
    };

#if 0 && LV_USE_FREETYPE
        lv_result_t res = lv_freetype_init(128);
        if (res == LV_RESULT_OK)
        {
                ESP_LOGI(TAG, "Freetype initialized successfully");
        }
        else
        {
                ESP_LOGW(TAG, "Freetype failed to initialize: %d", res);
        }
#endif
}

/* Find a font in the registry by its name */
const lv_font_t *HaspFonts::getByName(const char *name) const
{
    if (!name)
        return nullptr;

    auto builtin = builtin_fonts.find(name);

    if (builtin != builtin_fonts.end())
        return builtin->second;

    auto it = fonts.find(name);

    if (it != fonts.end())
        // return &it->second->font;
        return it->second->font;

    return nullptr;
}

/* Return the name of a registered font */
const char *HaspFonts::get_name(const lv_font_t *font) const
{
    if (!font)
        return nullptr;

    for (const auto &[name, builtin] : builtin_fonts) {
        if (builtin == font)
            return name.c_str();
    }

    for (const auto &[name, handle] : fonts) {
        // if (&handle->font == font)
        if (handle->font == font)
            return name.c_str();
    }

    return nullptr;
}

bool HaspFonts::is_font_file_in_use(const std::string &path) const
{
    for (const auto &[name, handle] : fonts) {
        if (handle->file && handle->file->path == path) {
            return true;
        }
    }

    return false;
}

void HaspFonts::deactivate_font(HaspFontHandle &handle)
{
    if (!handle.active)
        return;

    const lv_font_t *fallback = LV_FONT_DEFAULT;

    // handle.font = *fallback;
    // handle.font.fallback = fallback;

    // handle.font = fallback;
    // handle.font->fallback = fallback;

    handle.active = false;
}

void HaspFonts::activate_font(HaspFontHandle &handle)
{
    if (handle.active || !handle.resource)
        return;

    // handle.font = *handle.resource;
    handle.font = handle.resource;
    // handle.font->fallback = LV_FONT_DEFAULT;
    // handle.font->fallback = NULL;

    handle.active = true;
}

lv_font_t *HaspFonts::create_font_resource(const HaspFontFile &file, uint32_t size)
{
    const char *path = file.path.c_str();

    if (path[0] == '\0') {
        ESP_LOGE(TAG, "Empty font path");
        return nullptr;
    }

    size_t len = strlen(path);
    bool is_bin = (len >= 4 && strcasecmp(path + len - 4, ".bin") == 0);

    if (!is_bin && size < 8) {
        ESP_LOGE(TAG, "Invalid font size (%lu) for %s", (unsigned long)size, path);
        return nullptr;
    }

    lv_font_t *font = nullptr;

    if (is_bin) {
        // Binary fonts are currently loaded directly from LV_FS.
        font = lv_binfont_create(path);
    }

#if LV_USE_FREETYPE
    if (!font) {
        if (file.buffer) {
            //     font = lv_freetype_font_create_from_data(
            //         file.buffer,
            //         file.buffer_size,
            //         size,
            //         LV_FREETYPE_FONT_RENDER_MODE_BITMAP,
            //         LV_FREETYPE_FONT_STYLE_NORMAL
            //     );
        } else {
            lv_font_info_t info = {};
            lv_freetype_init_font_info(&info);
            info.name = path;
            info.size = size;
            info.weight = 0;
            info.kerning = LV_FONT_KERNING_NONE;
            info.render_mode = LV_FREETYPE_FONT_RENDER_MODE_BITMAP;
            info.style = LV_FREETYPE_FONT_STYLE_NORMAL;

            font = lv_freetype_font_create_with_info(&info);
        }
    }
#endif

#if LV_USE_TINY_TTF
    if (!font) {
        if (false && file.buffer) {
            // font = lv_tiny_ttf_create_data(file.buffer, file.buffer_size, size);
            font = lv_tiny_ttf_create_data_ex(file.buffer, file.buffer_size, size, LV_FONT_KERNING_NORMAL, 32);

        } else {
            // font = lv_tiny_ttf_create_file(path, size);
            font = lv_tiny_ttf_create_file_ex(path, size, LV_FONT_KERNING_NORMAL, 32);
        }
    }
#endif

    if (!font) {
        ESP_LOGE(TAG, "Failed to create font: %s (size %lu)", path, (unsigned long)size);
        return nullptr;
    }

    return font;
}

bool HaspFonts::reload_fonts(const std::string &path)
{
    auto file_it = files.find(path);

    if (file_it == files.end()) {
        ESP_LOGW(TAG, "Font file not registered: %s", path.c_str());
        return false;
    }

    HaspFontFile &file = file_it->second;

    if (file.loaded) {
        ESP_LOGD(TAG, "Font file already loaded: %s", path.c_str());
        return true;
    }

    std::vector<std::pair<HaspFontHandle *, lv_font_t *>> resources;

    // Create all resources first.
    for (auto &[name, handle] : fonts) {
        if (handle->file != &file)
            continue;

        lv_font_t *resource = create_font_resource(file, handle->font_size);

        if (!resource) {
            ESP_LOGE(TAG, "Failed to reload font: %s", name.c_str());

            // Roll back newly created resources.
            for (auto &[h, r] : resources) {
                destroy_font_resource(r, file);
            }

            return false;
        }

        resources.emplace_back(handle.get(), resource);
    }

    // All resources created successfully.
    for (auto &[handle, resource] : resources) {
        handle->resource = resource;
        activate_font(*handle);
    }

    file.loaded = true;

    ESP_LOGI(TAG, "Reloaded fonts from %s (%u fonts)", path.c_str(), (unsigned)resources.size());

    return true;
}

void HaspFonts::destroy_font_resource(lv_font_t *font, const HaspFontFile &file)
{
    if (!font)
        return;

    const char *path = file.path.c_str();

    size_t len = strlen(path);
    bool is_bin = (len >= 4 && strcasecmp(path + len - 4, ".bin") == 0);

    if (is_bin) {
        lv_binfont_destroy(font);
    } else {
#if LV_USE_FREETYPE
        lv_freetype_font_delete(font);
#elif LV_USE_TINY_TTF
        lv_tiny_ttf_destroy(font);
#endif
    }
}

bool HaspFonts::unload_fonts(const std::string &path)
{
    auto file_it = files.find(path);

    if (file_it == files.end()) {
        ESP_LOGW(TAG, "Font file not registered: %s", path.c_str());
        return false;
    }

    HaspFontFile &file = file_it->second;

    if (!file.loaded) {
        ESP_LOGD(TAG, "Font file already unloaded: %s", path.c_str());
        return true;
    }

    for (auto &[name, handle] : fonts) {
        if (handle->file != &file)
            continue;

        if (handle->resource) {
            // Switch the permanent handle to the default font first.
            deactivate_font(*handle);

            // Destroy the actual font resource.
            destroy_font_resource(handle->resource, file);

            handle->resource = nullptr;
        }

        // handle->active = false;  // duplicate
    }

    file.loaded = false;

    ESP_LOGI(TAG, "Unloaded fonts from %s", path.c_str());

    return true;
}
