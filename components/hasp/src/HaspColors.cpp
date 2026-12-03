#include "HaspColors.hpp"
#include "Hasp.hpp"  // Complete definition of Hasp

static const char *TAG = "COLR";

HaspColors::HaspColors(Hasp &parent) : parent(parent)
{}

bool HaspColors::fromJson(JsonVariantConst value, lv_color_t &color) const
{
    if (!value.is<const char *>())
        return false;

    const char *str = value.as<const char *>();

    if (str[0] != '#')
        return false;

    char *end;
    unsigned long rgb = strtoul(str + 1, &end, 16);

    if (*end != '\0' || end == str + 1 || rgb > 0xFFFFFF)
        return false;

    color = lv_color_hex(rgb);
    return true;
}

void HaspColors::toJson(lv_color_t color, JsonVariant value) const
{
    char buffer[8];
    uint32_t rgb = lv_color_to_u32(color) & 0xFFFFFF;
    snprintf(buffer, sizeof(buffer), "#%06X", (unsigned int)rgb);

    value.set(buffer);
}