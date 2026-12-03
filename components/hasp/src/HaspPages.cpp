#include "HaspPages.hpp"
#include "Hasp.hpp"  // Complete definition of Hasp

#include <string>
#include <unordered_map>

static const char *TAG = "PAGE";

HaspPages::HaspPages(Hasp &parent) : parent(parent)
{}

bool HaspPages::new_page(const char *name, const char *title)
{
    if (!name || !title || pages.count(name))
        return false;

    lv_obj_t *page = lv_obj_create(NULL);

    // Create page title
    lv_obj_t *label = lv_label_create(page);
    lv_label_set_text(label, title);
    lv_obj_set_name(label, "title");

    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 10);

    return add(name, page);
}

void HaspPages::init()
{
    pages.clear();

    new_page("home", "Home");
    new_page("settings", "Settings");
    new_page("wifi", "WiFi");
    new_page("mqtt", "MQTT");
    new_page("about", "About");

    load("home");
}

lv_obj_t *HaspPages::getByName(const char *name) const
{
    if (!name)
        return nullptr;

    auto it = pages.find(name);
    return (it != pages.end()) ? it->second : nullptr;
}

/**
 * @brief Finds the registered page name for a given page screen object.
 *
 * @param page Screen/page `lv_obj_t *` to look up.
 * @return Pointer to the stored page name string, or `nullptr` if not found.
 */
const char *HaspPages::get_name(lv_obj_t *page) const
{
    if (!page)
        return nullptr;

    for (const auto &entry : pages) {
        if (entry.second == page) {
            return entry.first.c_str();
        }
    }

    return nullptr;
}

bool HaspPages::add(const char *name, lv_obj_t *page)
{
    if (!name || !page)
        return false;

    // Reject duplicates: a page name must be unique
    if (pages.count(name))
        return false;

    pages.emplace(name, page);
    return true;
}

bool HaspPages::remove(const char *name)
{
    if (!name)
        return false;

    return pages.erase(name) > 0;
}

bool HaspPages::load(const char *name)
{
    lv_obj_t *page = getByName(name);
    if (!page)
        return false;

    lv_screen_load(page);
    return true;
}

bool HaspPages::unload(const char *name)
{
    lv_obj_t *page = getByName(name);
    if (!page)
        return false;

    // Only unload the page when it is the currently active screen
    if (lv_screen_active() != page)
        return false;

    lv_obj_delete(page);

    // Drop it from the registry (the pointer is dangling now)
    remove(name);
    return true;
}

bool HaspPages::navigate(const char *name)
{
    if (!name)
        return false;

    // Support simple relative targets in addition to absolute page names
    if (strcmp(name, "next") == 0) {
        return load_next();
    }
    if (strcmp(name, "previous") == 0 || strcmp(name, "prev") == 0) {
        return load_previous();
    }
    if (strcmp(name, "home") == 0 || strcmp(name, "root") == 0) {
        return load("home") || load("root");
    }
    if (strcmp(name, "back") == 0) {
        // TODO: maintain a history stack and pop the last page from it
        return load_previous();
    }

    return load(name);
}

bool HaspPages::load_next()
{
    if (pages.empty())
        return false;

    lv_obj_t *current = lv_screen_active();

    // Find the current page, then move to the following entry
    auto it = pages.begin();
    for (; it != pages.end(); ++it) {
        if (it->second == current)
            break;
    }
    if (it == pages.end()) {
        // Current screen is not a registered page: start at the first one
        load(pages.begin()->first.c_str());
        return true;
    }

    ++it;
    if (it == pages.end())
        it = pages.begin();  // wrap around

    return load(it->first.c_str());
}

bool HaspPages::load_previous()
{
    if (pages.empty())
        return false;

    lv_obj_t *current = lv_screen_active();

    // unordered_map iterators are forward-only, so remember the entry seen
    // just before the current page instead of decrementing the iterator.
    auto it = pages.begin();
    auto prev = pages.end();
    for (; it != pages.end(); ++it) {
        if (it->second == current)
            break;
        prev = it;
    }
    if (it == pages.end()) {
        load(pages.begin()->first.c_str());
        return true;
    }

    // The current page is the first entry: wrap around to the last one.
    if (prev == pages.end()) {
        prev = it;
        for (auto last = it; last != pages.end(); ++last) {
            prev = last;
        }
    }

    return load(prev->first.c_str());
}
