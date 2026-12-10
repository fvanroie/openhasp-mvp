#pragma once

#include <ArduinoJson.h>
#include <cstddef>
#include <lvgl.h>

namespace HaspProperties {

using Decoder = bool (*)(lv_property_t &prop, JsonVariantConst input, const char *name);
using Encoder = bool (*)(const lv_property_t &prop, JsonVariant output, const char *name);

struct Mapping
{
    lv_prop_id_t prop_id;
    Decoder decode;
    Encoder encode;
};

struct Table
{
    const Mapping *items;
    size_t count;
};

inline const Mapping *find_mapping(const Mapping *items, size_t item_count, lv_prop_id_t prop_id)
{
    if (items == nullptr) {
        return nullptr;
    }
    for (size_t i = 0; i < item_count; ++i) {
        if (items[i].prop_id == prop_id) {
            return &items[i];
        }
    }
    return nullptr;
}

inline const Mapping *find_mapping(const Table *tables, size_t table_count, lv_prop_id_t prop_id)
{
    if (tables == nullptr) {
        return nullptr;
    }
    for (size_t t = 0; t < table_count; ++t) {
        const Mapping *found = find_mapping(tables[t].items, tables[t].count, prop_id);
        if (found != nullptr) {
            return found;
        }
    }
    return nullptr;
}

inline bool decode_property(
    const Table *tables, size_t table_count, lv_property_t &prop, JsonVariantConst input, const char *name)
{
    const Mapping *mapping = find_mapping(tables, table_count, prop.id);
    if (mapping == nullptr || mapping->decode == nullptr) {
        return false;
    }
    return mapping->decode(prop, input, name);
}

inline bool encode_property(
    const Table *tables, size_t table_count, const lv_property_t &prop, JsonVariant output, const char *name)
{
    const Mapping *mapping = find_mapping(tables, table_count, prop.id);
    if (mapping == nullptr || mapping->encode == nullptr) {
        return false;
    }
    return mapping->encode(prop, output, name);
}

}  // namespace HaspProperties