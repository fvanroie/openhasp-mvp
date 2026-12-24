#pragma once

#include "lvgl.h"
#include <stdbool.h>
#include <stdint.h>

class Hasp;  // Forward declaration

/**
 * @brief Central LVGL v9.6 event dispatcher and translator for openHASP widgets.
 */
class HaspEvents {
  public:
    enum class EventId : uint8_t {
        OFF = 0,
        ON,
        DOWN,
        UP,
        SHORT,
        LONG,
        DOUBLE,
        TRIPLE,
        HOLD,
        RELEASE,
        CHANGED,
        LOST,
        LAST  // Sentinel value for bounds checking
    };

    explicit HaspEvents(Hasp &parent);
    void init();

    // Event id helpers (public: also used by the outbound value senders)
    static const char *getEventName(EventId id);
    static bool getEventState(EventId id);

    // Static C-compatible LVGL v9.6 event trampolines
    static void genericCb(lv_event_t *e);
    static void toggleCb(lv_event_t *e);
    static void selectorCb(lv_event_t *e);
    static void buttonCb(lv_event_t *e);
    static void sliderCb(lv_event_t *e);
    static void textareaCb(lv_event_t *e);
    static void btnmatrixCb(lv_event_t *e);
    static void alarmCb(lv_event_t *e);
    static void msgboxCb(lv_event_t *e);
    static void swipeCb(lv_event_t *e);

  private:
    // Instance widget handlers
    void handleGeneric(lv_obj_t *obj, lv_event_code_t code);
    void handleToggle(lv_obj_t *obj, lv_event_code_t code);
    void handleSelector(lv_obj_t *obj, lv_event_code_t code);
    void handleSlider(lv_obj_t *obj, lv_event_code_t code);
    void handleTextarea(lv_obj_t *obj, lv_event_code_t code);
    void handleBtnmatrix(lv_obj_t *obj, lv_event_code_t code);
    void handleAlarm(lv_obj_t *obj, lv_event_code_t code);
    void handleMsgbox(lv_obj_t *obj, lv_event_code_t code);
    void handleSwipe(lv_obj_t *obj, lv_event_code_t code);
    void handleDelete(lv_obj_t *obj);

    // Translation & script dispatch helpers
    bool translateEvent(lv_obj_t *obj, lv_event_code_t code, EventId &eventid);
    void dispatchScriptEvent(const char *eventname, const char *json);
    void updateGroup(uint8_t group, lv_obj_t *obj, bool power, int32_t val, int32_t min, int32_t max);
    void logEvent(const char *name, lv_event_code_t code) const;

    Hasp &parent;
    lv_obj_t *_lastObjSent = nullptr;
    int32_t _lastValueSent = 0;
};