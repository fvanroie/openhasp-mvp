#include "HaspStyles.hpp"
#include "Hasp.hpp"  // Complete definition of Hasp

#include <string>
#include <unordered_map>

static const char *TAG = "STYL";

HaspStyles::HaspStyles(Hasp &parent) : parent(parent)
{}

void HaspStyles::init()
{
    // The registry only references externally managed styles; it does not
    // own them, so clearing must not reset or free the lv_style_t objects.
    styles.clear();
}

lv_style_t *HaspStyles::getByName(const char *name) const
{
    if (!name)
        return nullptr;

    auto it = styles.find(name);
    return (it != styles.end()) ? it->second : nullptr;
}

const char *HaspStyles::get_name(lv_style_t *style) const
{
    if (!style)
        return nullptr;

    for (const auto &entry : styles) {
        if (entry.second == style) {
            return entry.first.c_str();
        }
    }

    return nullptr;
}

bool HaspStyles::add(const char *name, lv_style_t *style)
{
    if (!name || !style)
        return false;

    // Reject duplicates: a style name must be unique
    if (styles.count(name))
        return false;

    // Store a reference to the caller-managed style (no copy, no ownership)
    styles.emplace(name, style);
    return true;
}

bool HaspStyles::remove(const char *name)
{
    if (!name)
        return false;

    // Only drops the registry entry; the style itself stays owned by the caller
    return styles.erase(name) > 0;
}
