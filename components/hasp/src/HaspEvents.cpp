#include "HaspEvents.hpp"
#include "Hasp.hpp"
#include "esp_log.h"
#include <ArduinoJson.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>

static const char *TAG = "EVNT";

HaspEvents::HaspEvents(Hasp &parent) : parent(parent)
{}

void HaspEvents::init()
{
    _lastObjSent = nullptr;
    _lastValueSent = INT32_MAX;
}

// ============================================================================
// Outbound Value Senders (ported from openHASP)
// Log-only for now. Phase 4 extends event_send_object_data() with
// "{page}.{object}" topic resolution and fan-out to registered state sinks
// (MQTT/HTTP/WS/Syslog).
// ============================================================================

static void event_send_object_data(lv_obj_t *obj, const char *data)
{
    if (!obj || !data) {
        return;
    }

    // get_identifier() already includes the page name, e.g. "home/btn1"
    const std::string identifier = hasp.objects.get_identifier(obj);
    const char *topic = identifier.empty() ? "unknown" : identifier.c_str();

    ESP_LOGI(TAG, "%s => %s", topic, data);

    // Phase 4: fan out to the sinks registered on the dispatcher
    // hasp.dispatch.dispatch_state(topic, data);
}

// Send out events with a val attribute
static void event_object_val_event(lv_obj_t *obj, uint8_t eventid, int32_t val)
{
    char data[512];
    const char *eventname = HaspEvents::getEventName(static_cast<HaspEvents::EventId>(eventid));
    if (const char *tag = hasp.objects.getTag(obj)) {
        snprintf(data,
            sizeof(data),
            "{\"event\":\"%s\",\"val\":%ld,\"tag\":%s}",
            eventname,
            static_cast<long>(val),
            tag);
    } else {
        snprintf(data, sizeof(data), "{\"event\":\"%s\",\"val\":%ld}", eventname, static_cast<long>(val));
    }
    event_send_object_data(obj, data);
}

// Send out events with a val and text attribute
static void event_object_selection_changed(lv_obj_t *obj, uint8_t eventid, int32_t val, const char *text)
{
    char data[512];
    char serialized_text[256];
    {
        JsonDocument doc;
        doc.set(text ? text : "");  // serializeJson() emits a properly escaped JSON string
        serializeJson(doc, serialized_text, sizeof(serialized_text));
    }

    const char *eventname = HaspEvents::getEventName(static_cast<HaspEvents::EventId>(eventid));
    if (const char *tag = hasp.objects.getTag(obj)) {
        snprintf(data,
            sizeof(data),
            "{\"event\":\"%s\",\"val\":%ld,\"text\":%s,\"tag\":%s}",
            eventname,
            static_cast<long>(val),
            serialized_text,
            tag);
    } else {
        snprintf(data,
            sizeof(data),
            "{\"event\":\"%s\",\"val\":%ld,\"text\":%s}",
            eventname,
            static_cast<long>(val),
            serialized_text);
    }
    event_send_object_data(obj, data);
}

// ============================================================================
// Static C Trampolines with Fast Event Filtering
// ============================================================================

void HaspEvents::genericCb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
        case LV_EVENT_PRESSED:
        case LV_EVENT_SHORT_CLICKED:
        case LV_EVENT_CLICKED:
        case LV_EVENT_DOUBLE_CLICKED:
        case LV_EVENT_TRIPLE_CLICKED:
        case LV_EVENT_LONG_PRESSED:
        case LV_EVENT_LONG_PRESSED_REPEAT:
        case LV_EVENT_PRESS_LOST:
        case LV_EVENT_RELEASED:
        case LV_EVENT_GESTURE:
        case LV_EVENT_DELETE:
            break;
        default:
            return;
    }

    auto *self = static_cast<HaspEvents *>(lv_event_get_user_data(e));
    if (self)
        self->handleGeneric(lv_event_get_target_obj(e), code);
}

void HaspEvents::toggleCb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
        case LV_EVENT_PRESSED:
        case LV_EVENT_VALUE_CHANGED:
        case LV_EVENT_RELEASED:
        case LV_EVENT_GESTURE:
        case LV_EVENT_DELETE:
            break;
        default:
            return;
    }

    auto *self = static_cast<HaspEvents *>(lv_event_get_user_data(e));
    if (self)
        self->handleToggle(lv_event_get_target_obj(e), code);
}

void HaspEvents::buttonCb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target_obj(e);
    if (lv_obj_is_checkable(obj)) {
        toggleCb(e);
    } else {
        genericCb(e);
    }
}

void HaspEvents::sliderCb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
        case LV_EVENT_PRESSED:
        case LV_EVENT_VALUE_CHANGED:
        case LV_EVENT_LONG_PRESSED:
        case LV_EVENT_LONG_PRESSED_REPEAT:
        case LV_EVENT_RELEASED:
        case LV_EVENT_GESTURE:
        case LV_EVENT_DELETE:
            break;
        default:
            return;
    }

    auto *self = static_cast<HaspEvents *>(lv_event_get_user_data(e));
    if (self)
        self->handleSlider(lv_event_get_target_obj(e), code);
}

void HaspEvents::selectorCb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
        case LV_EVENT_PRESSED:
        case LV_EVENT_VALUE_CHANGED:
        case LV_EVENT_RELEASED:
        case LV_EVENT_GESTURE:
        case LV_EVENT_DELETE:
            break;
        default:
            return;
    }

    auto *self = static_cast<HaspEvents *>(lv_event_get_user_data(e));
    if (self)
        self->handleSelector(lv_event_get_target_obj(e), code);
}

void HaspEvents::textareaCb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
        case LV_EVENT_VALUE_CHANGED:
        case LV_EVENT_FOCUSED:
        case LV_EVENT_DEFOCUSED:
        case LV_EVENT_GESTURE:
        case LV_EVENT_DELETE:
            break;
        default:
            return;
    }

    auto *self = static_cast<HaspEvents *>(lv_event_get_user_data(e));
    if (self)
        self->handleTextarea(lv_event_get_target_obj(e), code);
}

void HaspEvents::btnmatrixCb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
        case LV_EVENT_PRESSED:
        case LV_EVENT_VALUE_CHANGED:
        case LV_EVENT_RELEASED:
        case LV_EVENT_GESTURE:
        case LV_EVENT_DELETE:
            break;
        default:
            return;
    }

    auto *self = static_cast<HaspEvents *>(lv_event_get_user_data(e));
    if (self)
        self->handleBtnmatrix(lv_event_get_target_obj(e), code);
}

#if 0  // Disabled: handleAlarm() is not implemented yet (handler is #if 0 below)
void HaspEvents::alarmCb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
        case LV_EVENT_PRESSED:
        case LV_EVENT_VALUE_CHANGED:
        case LV_EVENT_RELEASED:
        case LV_EVENT_GESTURE:
        case LV_EVENT_DELETE:
            break;
        default:
            return;
    }

    auto *self = static_cast<HaspEvents *>(lv_event_get_user_data(e));
    if (self)
        self->handleAlarm(lv_event_get_target_obj(e), code);
}
#endif

#if 0 && LV_USE_MSGBOX  // Disabled: handleMsgbox() not implemented yet; keep LV_USE_MSGBOX when re-enabling
void HaspEvents::msgboxCb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code != LV_EVENT_RELEASED && code != LV_EVENT_DELETE) {
        return;
    }

    auto *self = static_cast<HaspEvents *>(lv_event_get_user_data(e));
    if (self)
        self->handleMsgbox(lv_event_get_target_obj(e), code);
}
#endif

void HaspEvents::swipeCb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_GESTURE) {
        return;
    }

    auto *self = static_cast<HaspEvents *>(lv_event_get_user_data(e));
    if (self)
        self->handleSwipe(lv_event_get_target_obj(e), LV_EVENT_GESTURE);
}

// ============================================================================
// Translation & Script Dispatch Helpers
// ============================================================================

bool HaspEvents::translateEvent(lv_obj_t *obj, lv_event_code_t code, EventId &eventid)
{
    switch (code) {
        case LV_EVENT_GESTURE:
            handleSwipe(obj, code);
            break;

        case LV_EVENT_DELETE:
            ESP_LOGV(TAG, "Object deleted: %p", obj);
            handleDelete(obj);
            break;

        case LV_EVENT_PRESSED:
            // LVGL resets inactive_time automatically on press; HaspIdle timer picks it up,
            // or you can notify parent.idle directly if needed.
            eventid = EventId::DOWN;
            return true;

        case LV_EVENT_LONG_PRESSED_REPEAT:
        case LV_EVENT_LONG_PRESSED:
            eventid = EventId::CHANGED;
            return true;

        case LV_EVENT_RELEASED:
            eventid = EventId::UP;
            return true;

        case LV_EVENT_VALUE_CHANGED:
            eventid = EventId::CHANGED;
            return true;

        default:
            break;
    }

    return false;
}

void HaspEvents::dispatchScriptEvent(const char *eventname, const char *json)
{
    if (!eventname || !json) {
        return;
    }

    JsonDocument doc;

    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
    JsonDocument filter;
    filter.to<JsonObject>()[eventname] = true;
    DeserializationError jsonError = deserializeJson(doc, json, DeserializationOption::Filter(filter));
    #pragma GCC diagnostic pop

    if (jsonError) {
        ESP_LOGW(TAG, "JSON error in script event '%s': %s", eventname, jsonError.c_str());
        return;
    }

    JsonVariantConst command = doc[eventname];
    if (command.isNull()) {
        return;
    }

    // Re-serialize the command and route it through the standard message queue
    // so it is parsed on the LVGL thread like any other inbound command.
    std::string payload;
    if (serializeJson(command, payload) == 0) {
        return;
    }

    HaspMessage msg;
    msg.set_source(MessageSource::Hasp);
    msg.static_topic("hasp/event");
    if (!msg.copy_msg_txt(payload.c_str())) {
        ESP_LOGW(TAG, "Failed to allocate script event payload for '%s'", eventname);
        return;
    }

    if (!parent.enqueue(msg)) {
        // parent.enqueue() releases the message buffers itself on failure
        ESP_LOGW(TAG, "Failed to enqueue script event '%s'", eventname);
    }
}

const char *HaspEvents::getEventName(EventId id)
{
    switch (id) {
        case EventId::OFF:
            return "off";
        case EventId::ON:
            return "on";
        case EventId::DOWN:
            return "down";
        case EventId::UP:
            return "up";
        case EventId::SHORT:
            return "short";
        case EventId::LONG:
            return "long";
        case EventId::DOUBLE:
            return "double";
        case EventId::TRIPLE:
            return "triple";
        case EventId::HOLD:
            return "hold";
        case EventId::RELEASE:
            return "release";
        case EventId::CHANGED:
            return "changed";
        case EventId::LOST:
            return "lost";
        default:
            return "unknown";
    }
}

bool HaspEvents::getEventState(EventId id)
{
    switch (id) {
        case EventId::ON:
        case EventId::DOWN:
        case EventId::SHORT:
        case EventId::LONG:
        case EventId::HOLD:
            return true;
        default:
            return false;
    }
}

// ============================================================================
// Instance Widget Handlers (LVGL v9.6)
// ============================================================================

void HaspEvents::handleGeneric(lv_obj_t *obj, lv_event_code_t code)
{
    logEvent("generic", code);
    _lastObjSent = obj;

    EventId eventId = EventId::LOST;

    switch (code) {
        case LV_EVENT_GESTURE:
            handleSwipe(obj, code);
            return;

        case LV_EVENT_PRESSED:
            eventId = EventId::DOWN;
            break;

        case LV_EVENT_CLICKED:
            if (_lastValueSent != static_cast<int32_t>(EventId::LOST) &&
                _lastValueSent != static_cast<int32_t>(EventId::UP) &&
                _lastValueSent != static_cast<int32_t>(EventId::DOUBLE) &&
                _lastValueSent != static_cast<int32_t>(EventId::TRIPLE)) {
                eventId = EventId::LONG;
            } else {
                return;
            }
            break;

        case LV_EVENT_SHORT_CLICKED:
            if (_lastValueSent != static_cast<int32_t>(EventId::LOST)) {
                eventId = EventId::UP;
            } else {
                return;
            }
            break;

        case LV_EVENT_DOUBLE_CLICKED:
            if (_lastValueSent != static_cast<int32_t>(EventId::LOST)) {
                eventId = EventId::DOUBLE;
            } else {
                return;
            }
            break;

        case LV_EVENT_TRIPLE_CLICKED:
            if (_lastValueSent != static_cast<int32_t>(EventId::LOST)) {
                eventId = EventId::TRIPLE;
            } else {
                return;
            }
            break;

        case LV_EVENT_LONG_PRESSED:
            if (_lastValueSent != static_cast<int32_t>(EventId::LOST)) {
                eventId = EventId::LONG;
            } else {
                return;
            }
            break;

        case LV_EVENT_LONG_PRESSED_REPEAT:
            if (_lastValueSent != static_cast<int32_t>(EventId::LOST)) {
                eventId = EventId::HOLD;
            } else {
                return;
            }
            break;

        case LV_EVENT_PRESS_LOST:
            _lastValueSent = static_cast<int32_t>(EventId::LOST);
            return;

        case LV_EVENT_RELEASED:
            if (_lastValueSent == static_cast<int32_t>(EventId::UP) ||
                _lastValueSent == static_cast<int32_t>(EventId::DOUBLE) ||
                _lastValueSent == static_cast<int32_t>(EventId::TRIPLE)) {
                return;
            }
            eventId = EventId::RELEASE;
            break;

        case LV_EVENT_DELETE:
            handleDelete(obj);
            return;

        case LV_EVENT_PRESSING:
        case LV_EVENT_FOCUSED:
        case LV_EVENT_DEFOCUSED:
            return;

        default:
            ESP_LOGW(TAG, "Unknown generic object event: %d", code);
            return;
    }

    _lastValueSent = static_cast<int32_t>(eventId);
    const char *eventname = getEventName(eventId);

    if (const char *action = parent.objects.getAction(obj)) {
        dispatchScriptEvent(eventname, action);
    } else {
        char data[512];
        if (const char *tag = parent.objects.getTag(obj)) {
            snprintf(data, sizeof(data), "{\"event\":\"%s\",\"tag\":%s}", eventname, tag);
        } else {
            snprintf(data, sizeof(data), "{\"event\":\"%s\"}", eventname);
        }
        event_send_object_data(obj, data);
    }

    // auto *udata = static_cast<hasp_obj_user_data_t *>(lv_obj_get_user_data(obj));
    // if (udata && udata->groupid && eventId != EventId::LONG && eventId != EventId::HOLD) {
    //     bool state = getEventState(eventId);
    //     updateGroup(udata->groupid,
    //         obj,
    //         state,
    //         state ? 1 : 0,
    //         static_cast<int32_t>(EventId::OFF),
    //         static_cast<int32_t>(EventId::ON));
    // }
}

void HaspEvents::handleToggle(lv_obj_t *obj, lv_event_code_t code)
{
    logEvent("toggle", code);
    _lastObjSent = obj;

    EventId eventId;
    if (!translateEvent(obj, code, eventId)) {
        return;
    }
    if (eventId != EventId::DOWN && eventId != EventId::UP) {
        return;
    }

    if (lv_obj_check_type(obj, &lv_switch_class) || lv_obj_check_type(obj, &lv_checkbox_class) ||
        lv_obj_check_type(obj, &lv_button_class)) {
        _lastValueSent = lv_obj_has_state(obj, LV_STATE_CHECKED) ? 1 : 0;
    } else {
        return;
    }

    event_object_val_event(obj, static_cast<uint8_t>(eventId), _lastValueSent);

    // auto *udata = static_cast<hasp_obj_user_data_t *>(lv_obj_get_user_data(obj));
    // if (udata && udata->groupid && eventId == EventId::UP) {
    //     updateGroup(udata->groupid,
    //         obj,
    //         _lastValueSent != 0,
    //         _lastValueSent,
    //         static_cast<int32_t>(EventId::OFF),
    //         static_cast<int32_t>(EventId::ON));
    // }
}

void HaspEvents::handleSelector(lv_obj_t *obj, lv_event_code_t code)
{
    logEvent("selector", code);

    EventId eventId;
    if (!translateEvent(obj, code, eventId)) {
        return;
    }

    char buffer[128] = "";
    uint32_t val = 0;
    uint32_t max = 0;

    if (lv_obj_check_type(obj, &lv_dropdown_class)) {
        val = lv_dropdown_get_selected(obj);
        max = lv_dropdown_get_option_count(obj) - 1;
        lv_dropdown_get_selected_str(obj, buffer, sizeof(buffer));
    } else if (lv_obj_check_type(obj, &lv_roller_class)) {
        val = lv_roller_get_selected(obj);
        max = lv_roller_get_option_count(obj) - 1;
        lv_roller_get_selected_str(obj, buffer, sizeof(buffer));
    } else if (lv_obj_check_type(obj, &lv_tabview_class)) {
        val = lv_tabview_get_tab_active(obj);
        max = lv_tabview_get_tab_count(obj) - 1;

        lv_obj_t *tab_bar = lv_tabview_get_tab_bar(obj);
        lv_obj_t *tab_btn = tab_bar ? lv_obj_get_child(tab_bar, val) : nullptr;
        lv_obj_t *lbl = tab_btn ? lv_obj_get_child(tab_btn, 0) : nullptr;
        if (lbl) {
            strncpy(buffer, lv_label_get_text(lbl), sizeof(buffer) - 1);
            buffer[sizeof(buffer) - 1] = '\0';
        }
    }
#if LV_USE_TABLE > 0
    else if (lv_obj_check_type(obj, &lv_table_class)) {
        uint32_t row = LV_TABLE_CELL_NONE;
        uint32_t col = LV_TABLE_CELL_NONE;
        lv_table_get_selected_cell(obj, &row, &col);
        if (row == LV_TABLE_CELL_NONE || col == LV_TABLE_CELL_NONE) {
            return;
        }

        const char *txt = lv_table_get_cell_value(obj, row, col);
        if (txt) {
            strncpy(buffer, txt, sizeof(buffer) - 1);
            buffer[sizeof(buffer) - 1] = '\0';
        }

        // char property[48];
        // snprintf(property,
        //     sizeof(property),
        //     "row\":%lu,\"col\":%lu,\"text",
        //     static_cast<unsigned long>(row),
        //     static_cast<unsigned long>(col));
        // attr_out_str(obj, property, buffer);
        return;
    }
#endif
    else {
        return;
    }

    if (eventId == EventId::CHANGED && _lastValueSent == static_cast<int32_t>(val) && _lastObjSent == obj) {
        return;
    }

    _lastValueSent = static_cast<int32_t>(val);
    _lastObjSent = obj;
    event_object_selection_changed(obj, static_cast<uint8_t>(eventId), val, buffer);

    // auto *udata = static_cast<hasp_obj_user_data_t *>(lv_obj_get_user_data(obj));
    // if (udata && udata->groupid && max > 0) {
    //     if (eventId == EventId::UP || eventId == EventId::CHANGED) {
    //         updateGroup(udata->groupid, obj, _lastValueSent != 0, _lastValueSent, 0, max);
    //     }
    // }
}

void HaspEvents::handleSlider(lv_obj_t *obj, lv_event_code_t code)
{
    logEvent("slider", code);

    EventId eventId;
    if (!translateEvent(obj, code, eventId)) {
        return;
    }

    int32_t val = 0;
    int32_t min = 0;
    int32_t max = 100;

    if (lv_obj_check_type(obj, &lv_slider_class)) {
        val = lv_slider_get_value(obj);
        min = lv_slider_get_min_value(obj);
        max = lv_slider_get_max_value(obj);
    } else if (lv_obj_check_type(obj, &lv_arc_class)) {
        val = lv_arc_get_value(obj);
        min = lv_arc_get_min_value(obj);
        max = lv_arc_get_max_value(obj);
    } else if (lv_obj_check_type(obj, &lv_spinbox_class)) {
        val = lv_spinbox_get_value(obj);
        min = lv_spinbox_get_min_value(obj);
        max = lv_spinbox_get_max_value(obj);
    } else {
        return;
    }

    if (eventId == EventId::CHANGED && _lastValueSent == val && _lastObjSent == obj) {
        return;
    }

    _lastValueSent = val;
    _lastObjSent = obj;
    event_object_val_event(obj, static_cast<uint8_t>(eventId), val);

    // auto *udata = static_cast<hasp_obj_user_data_t *>(lv_obj_get_user_data(obj));
    // if (udata && udata->groupid) {
    //     updateGroup(udata->groupid, obj, val != min, val, min, max);
    // }
}

void HaspEvents::handleTextarea(lv_obj_t *obj, lv_event_code_t code)
{
    logEvent("textarea", code);

    if (code == LV_EVENT_GESTURE) {
        handleSwipe(obj, code);
        return;
    }
    if (code == LV_EVENT_DELETE) {
        handleDelete(obj);
        return;
    }

    if (code == LV_EVENT_VALUE_CHANGED) {
        EventId eventId;
        if (!translateEvent(obj, code, eventId)) {
            return;
        }

        char data[1024];
        const char *eventname = getEventName(eventId);
        if (const char *tag = parent.objects.getTag(obj)) {
            snprintf(data,
                sizeof(data),
                "{\"event\":\"%s\",\"text\":\"%s\",\"tag\":%s}",
                eventname,
                lv_textarea_get_text(obj),
                tag);
        } else {
            snprintf(data, sizeof(data), "{\"event\":\"%s\",\"text\":\"%s\"}", eventname, lv_textarea_get_text(obj));
        }
        event_send_object_data(obj, data);
    } else if (code == LV_EVENT_FOCUSED) {
        lv_obj_set_style_opa(obj, LV_OPA_COVER, LV_PART_CURSOR);
    } else if (code == LV_EVENT_DEFOCUSED) {
        lv_obj_set_style_opa(obj, LV_OPA_TRANSP, LV_PART_CURSOR);
    }
}

void HaspEvents::handleBtnmatrix(lv_obj_t *obj, lv_event_code_t code)
{
    logEvent("btnmatrix", code);

    EventId eventId;
    if (!translateEvent(obj, code, eventId)) {
        return;
    }

    char buffer[128] = "";
    uint32_t val = lv_buttonmatrix_get_selected_button(obj);
    if (val != LV_BUTTONMATRIX_BUTTON_NONE) {
        const char *txt = lv_buttonmatrix_get_button_text(obj, val);
        if (txt) {
            strncpy(buffer, txt, sizeof(buffer) - 1);
            buffer[sizeof(buffer) - 1] = '\0';
        }
    }

    if (eventId == EventId::CHANGED && _lastValueSent == static_cast<int32_t>(val) && _lastObjSent == obj) {
        return;
    }

    _lastValueSent = static_cast<int32_t>(val);
    _lastObjSent = obj;
    event_object_selection_changed(obj, static_cast<uint8_t>(eventId), val, buffer);
}

#if 0
void HaspEvents::handleAlarm(lv_obj_t *obj, lv_event_code_t code)
{
    logEvent("alarm", code);

    EventId eventId;
    if (!translateEvent(obj, code, eventId)) {
        return;
    }

    uint32_t val = lv_buttonmatrix_get_selected_button(obj);
    if (val != LV_BUTTONMATRIX_BUTTON_NONE && eventId == EventId::UP) {
        lv_obj_t *ta = hasp_find_obj_from_parent_id(lv_obj_get_parent(obj), 5);
        const char *txt = lv_buttonmatrix_get_button_text(obj, val);
        if (ta && txt) {
            if (!strcmp(txt, LV_SYMBOL_BACKSPACE)) {
                lv_textarea_delete_char(ta);
            } else if (!strcmp(txt, LV_SYMBOL_CLOSE)) {
                lv_textarea_set_text(ta, "");
            } else if (strlen(txt) == 1) {
                lv_textarea_add_text(ta, txt);
            }
        }
    }

    if (eventId == EventId::CHANGED && _lastValueSent == static_cast<int32_t>(val) && _lastObjSent == obj) {
        return;
    }

    _lastValueSent = static_cast<int32_t>(val);
    _lastObjSent = obj;
}
#endif

#if 0
void HaspEvents::handleMsgbox(lv_obj_t *btn, lv_event_code_t code)
{
    logEvent("msgbox", code);

    if (code == LV_EVENT_DELETE) {
        handleDelete(btn);
        return;
    }

    // In LVGL v9.6, msgboxCb is attached to each footer lv_button;
    // its parent is the footer container and its grandparent is the lv_msgbox.
    lv_obj_t *footer = btn ? lv_obj_get_parent(btn) : nullptr;
    lv_obj_t *mbox = footer ? lv_obj_get_parent(footer) : nullptr;
    if (!mbox) {
        return;
    }

    EventId eventId;
    if (!translateEvent(mbox, code, eventId)) {
        return;
    }

    char buffer[128] = "";
    uint32_t val = lv_obj_get_index(btn);
    lv_obj_t *lbl = lv_obj_get_child(btn, 0);
    if (lbl) {
        const char *txt = lv_label_get_text(lbl);
        if (txt) {
            strncpy(buffer, txt, sizeof(buffer) - 1);
            buffer[sizeof(buffer) - 1] = '\0';
        }
    }

    if (eventId == EventId::UP || eventId == EventId::RELEASE) {
        lv_msgbox_close(mbox);
    }

    if (eventId == EventId::CHANGED && _lastValueSent == static_cast<int32_t>(val) && _lastObjSent == mbox) {
        return;
    }

    _lastValueSent = static_cast<int32_t>(val);
    _lastObjSent = mbox;
    event_object_selection_changed(mbox, static_cast<uint8_t>(eventId), val, buffer);
}
#endif

void HaspEvents::handleSwipe(lv_obj_t *obj, lv_event_code_t code)
{
    if (code != LV_EVENT_GESTURE) {
        return;
    }

    if (const char *swipe = parent.objects.getSwipe(obj)) {
        lv_indev_t *indev = lv_indev_active();
        lv_dir_t dir = indev ? lv_indev_get_gesture_dir(indev) : LV_DIR_NONE;
        switch (dir) {
            case LV_DIR_LEFT:
                dispatchScriptEvent("left", swipe);
                break;
            case LV_DIR_RIGHT:
                dispatchScriptEvent("right", swipe);
                break;
            case LV_DIR_BOTTOM:
                dispatchScriptEvent("down", swipe);
                break;
            case LV_DIR_TOP:
                dispatchScriptEvent("up", swipe);
                break;
            default:
                break;
        }
    }
}

void HaspEvents::handleDelete(lv_obj_t *obj)
{
    if (_lastObjSent == obj) {
        _lastObjSent = nullptr;
    }
    // delete_event_handler(obj, LV_EVENT_DELETE);
}

void HaspEvents::updateGroup(uint8_t group, lv_obj_t *obj, bool power, int32_t val, int32_t min, int32_t max)
{
    // hasp_update_value_t value = {
    //     .obj = obj,
    //     .group = group,
    //     .min = min,
    //     .max = max,
    //     .val = val,
    //     .power = power,
    // };
    // dispatch_normalized_group_values(value);
}

void HaspEvents::logEvent(const char *name, lv_event_code_t code) const
{
    ESP_LOGV(TAG, "%s event: %d", name, code);
}