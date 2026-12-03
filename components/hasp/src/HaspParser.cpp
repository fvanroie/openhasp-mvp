#include "HaspParser.hpp"
#include "Hasp.hpp"
#include "utils/HaspMessageReader.hpp"
#include "utils/LvfsFileReader.hpp"

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include <cstring>
#include <utility>

namespace {

constexpr const char *TAG = "PARS";
constexpr TickType_t kEnqueueWaitTicks = pdMS_TO_TICKS(100);

/**
 * @brief Allocates a heap or PSRAM duplicate of a non-empty topic string.
 * @param topic Source topic string to duplicate.
 * @return Newly allocated null-terminated string, or `nullptr` if empty or allocation fails.
 */
char *dup_topic_string(const char *topic)
{
    if (!topic || !*topic) {
        return nullptr;
    }

    const size_t len = std::strlen(topic) + 1;
    char *copy = static_cast<char *>(heap_caps_malloc(len, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!copy) {
        copy = static_cast<char *>(heap_caps_malloc(len, MALLOC_CAP_8BIT));
    }
    if (copy) {
        std::memcpy(copy, topic, len);
    }
    return copy;
}

}  // namespace

/**
 * @brief Constructs a parser bound to its parent `Hasp` orchestrator.
 * @param parent Owning `Hasp` instance used for record dispatch and context access.
 */
HaspParser::HaspParser(Hasp &parent) : _parent(parent)
{
    _stream_stack.reserve(kMaxStreamDepth);
}

/** @brief Destroys the parser and releases all active frames and queued messages. */
HaspParser::~HaspParser()
{
    clear();
}

/**
 * @brief Allocates the FreeRTOS ingress queue and resets high-water tracking.
 * @param queue_length Maximum number of `HaspMessage` entries in the queue.
 */
void HaspParser::init(size_t queue_length)
{
    clear();

    if (queue_length == 0) {
        queue_length = 16;
    }

    _high_water_mark.store(0, std::memory_order_release);
    _queue = xQueueCreate(static_cast<UBaseType_t>(queue_length), sizeof(HaspMessage));
    if (!_queue) {
        ESP_LOGE(TAG, "Failed to create HaspParser queue (len=%u)", static_cast<unsigned>(queue_length));
    }

    _timer = lv_timer_create(&HaspParser::timer_callback, TIMER_PERIOD_MS, this);
    if (!_timer) {
        ESP_LOGE(TAG, "Failed to create HaspParser LVGL timer");
    }
}

void HaspParser::timer_callback(lv_timer_t *timer)
{
    HaspParser *self = static_cast<HaspParser *>(lv_timer_get_user_data(timer));

    if (!self)
        return;

    self->process_messages(MAX_MESSAGES_PER_TICK, 20U * 1000U, self->_context);
}

/**
 * @brief Enqueues a constructed `HaspMessage` for LVGL-thread parsing.
 *
 * Thread-safe across producer tasks. Transfers message buffer ownership into the
 * queue on success; calls `msg.release()` immediately if queueing fails so no
 * heap or PSRAM allocation is leaked.
 *
 * @param msg Message envelope to enqueue.
 * @return `true` if queued, `false` if uninitialized or queue full.
 */
bool HaspParser::enqueue(HaspMessage &msg)
{
    if (!_queue) {
        ESP_LOGW(TAG, "enqueue: queue not initialized; releasing message");
        msg.release();
        return false;
    }

    HaspMessage queued_msg = msg;
    if (xQueueSend(_queue, &queued_msg, kEnqueueWaitTicks) != pdTRUE) {
        ESP_LOGW(TAG, "enqueue: queue full; dropping message");
        msg.release();
        return false;
    }

    msg.detach();
    update_high_water_mark();

    const UBaseType_t waiting = uxQueueMessagesWaiting(_queue);
    ESP_LOGW(TAG,
        "enqueue: queued msg (topic='%s', waiting=%u, hwm=%u, stack_depth=%u)",
        queued_msg.get_topic() ? queued_msg.get_topic() : "",
        static_cast<unsigned>(waiting),
        static_cast<unsigned>(high_water_mark()),
        static_cast<unsigned>(_stream_stack.size()));
    return true;
}

/** @brief Updates `_high_water_mark` if current queue depth exceeds prior peak. */
void HaspParser::update_high_water_mark()
{
    if (!_queue) {
        return;
    }

    const UBaseType_t current = uxQueueMessagesWaiting(_queue);
    UBaseType_t prev = _high_water_mark.load(std::memory_order_relaxed);
    while (
        current > prev &&
        !_high_water_mark.compare_exchange_weak(prev, current, std::memory_order_release, std::memory_order_relaxed)) {
    }
}

/**
 * @brief Validates `context.current_page` against live LVGL state.
 * @param ctx Parse context whose `current_page` pointer is checked.
 */
void HaspParser::validate_page(HaspParseContext &ctx) const
{
    if (!ctx.current_page) {
        return;
    }

#if LVGL_VERSION_MAJOR >= 9
    if (!lv_obj_is_valid(ctx.current_page)) {
        ctx.current_page = nullptr;
    }
#endif
}

/**
 * @brief Checks whether `path` is currently open anywhere on `_stream_stack`.
 * @param path Canonical file path to check.
 * @return `true` if `path` is already active on the stack, `false` otherwise.
 */
bool HaspParser::is_file_on_stack(const char *path) const
{
    if (!path || !*path) {
        return false;
    }

    for (const auto &frame : _stream_stack) {
        if (!frame.file_path.empty() && frame.file_path == path) {
            return true;
        }
    }
    return false;
}

/**
 * @brief Pushes a prepared `StreamFrame` onto `_stream_stack` and validates `context`.
 * @param frame Frame moved onto the stack; released if rejected.
 * @param ctx Parse context associated with the transition.
 * @return `true` if pushed, `false` if invalid or at max depth.
 */
bool HaspParser::push_frame(StreamFrame &&frame, HaspParseContext &ctx)
{
    if (!frame.reader) {
        ESP_LOGW(TAG, "push_frame: null reader for '%s'", frame.source_name ? frame.source_name : "<stream>");
        frame.release();
        return false;
    }

    if (_stream_stack.size() >= kMaxStreamDepth) {
        ESP_LOGW(TAG,
            "push_frame: max depth (%u) reached; dropping '%s'",
            static_cast<unsigned>(kMaxStreamDepth),
            frame.source_name ? frame.source_name : "<stream>");
        frame.release();
        return false;
    }

    validate_page(ctx);
    const char *name = frame.source_name ? frame.source_name : "<stream>";
    const char *path = frame.file_path.empty() ? "" : frame.file_path.c_str();
    _stream_stack.push_back(std::move(frame));

    ESP_LOGW(TAG,
        "push_frame: pushed '%s'%s%s -> stack_depth=%u",
        name,
        *path ? " path=" : "",
        path,
        static_cast<unsigned>(_stream_stack.size()));
    return true;
}

/**
 * @brief Pops the top `StreamFrame` from `_stream_stack` and validates `context`.
 * @param ctx Parse context associated with returning to the outer stream.
 */
void HaspParser::pop_frame(HaspParseContext &ctx)
{
    if (_stream_stack.empty()) {
        ESP_LOGW(TAG, "pop_frame: called on empty stack");
        return;
    }

    StreamFrame &top = _stream_stack.back();
    const char *name = top.source_name ? top.source_name : "<stream>";
    const size_t records = top.parsed;
    const size_t depth_before = _stream_stack.size();

    top.release();
    _stream_stack.pop_back();
    validate_page(ctx);

    ESP_LOGW(TAG,
        "pop_frame: popped '%s' (parsed=%u) -> stack_depth=%u (was %u)",
        name,
        static_cast<unsigned>(records),
        static_cast<unsigned>(_stream_stack.size()),
        static_cast<unsigned>(depth_before));
}

/**
 * @brief Pushes a nested LVFS JSONL file onto the active stack if safe to open.
 *
 * Rejects empty paths, stack overflow (`kMaxStreamDepth`), circular active inclusions
 * (`is_file_on_stack()`), and files that fail `lv_fs_open()`.
 *
 * @param path Canonical LVFS file path to stream.
 * @param topic Optional topic override inherited by records in the file.
 * @param ctx Parse context validated across the frame push.
 * @return `true` if the file stream was opened and pushed, `false` otherwise.
 */
bool HaspParser::push_lvfs_file(const char *path, const char *topic, HaspParseContext &ctx)
{
    if (!path || !*path) {
        ESP_LOGW(TAG, "Ignoring empty LVFS file path");
        return false;
    }

    if (is_file_on_stack(path)) {
        ESP_LOGW(TAG, "Circular LVFS include blocked for '%s'", path);
        return false;
    }

    auto file_reader = std::make_unique<LvfsFileReader>(path);
    if (!file_reader->is_open()) {
        ESP_LOGW(TAG, "Failed to open LVFS file '%s' (err=%d)", path, static_cast<int>(file_reader->open_status()));
        return false;
    }

    StreamFrame frame{};
    frame.file_path = path;
    frame.source_name = frame.file_path.c_str();
    frame.topic_override = dup_topic_string(topic);
    frame.reader = std::move(file_reader);

    return push_frame(std::move(frame), ctx);
}

/**
 * @brief Attempts to dequeue one `HaspMessage` when `_stream_stack` is empty.
 * @param ctx Parse context associated with the new stream.
 * @return `true` if a new message frame was pushed, `false` if queue empty or busy.
 */
bool HaspParser::dequeue_next_message(HaspParseContext &ctx)
{
    if (!_queue) {
        ESP_LOGW(TAG, "dequeue: _queue is null");
        return false;
    }

    if (!_stream_stack.empty()) {
        ESP_LOGW(TAG, "dequeue: skipped; stack not empty (depth=%u)", static_cast<unsigned>(_stream_stack.size()));
        return false;
    }

    HaspMessage msg{};
    if (xQueueReceive(_queue, &msg, 0) != pdTRUE) {
        // ESP_LOGW(TAG, "dequeue: queue empty");
        return false;
    }

    const UBaseType_t remaining = uxQueueMessagesWaiting(_queue);
    if (remaining > 0) {
        ESP_LOGW(TAG,
            "dequeue: popped msg (topic='%s', remaining_in_queue=%u)",
            msg.get_topic() ? msg.get_topic() : "",
            static_cast<unsigned>(remaining));
    }

    StreamFrame frame{};
    frame.msg = msg;
    frame.source_name = frame.msg.get_source_name();
    frame.reader = std::make_unique<HaspMessageReader>(frame.msg);

    return push_frame(std::move(frame), ctx);
}

/**
 * @brief Logs a JSONL parse error with record index, byte range, and bounded snippet.
 * @param source_name Source label (file path or message source).
 * @param record_num One-based record counter within the current stream.
 * @param start Byte offset where `deserializeJson` began.
 * @param end Byte offset where `deserializeJson` stopped.
 * @param error ArduinoJson deserialization error code.
 * @param reader Active stream reader used to seek and read a short snippet.
 */
void HaspParser::log_jsonl_error(const char *source_name,
    size_t record_num,
    size_t start,
    size_t end,
    DeserializationError error,
    HaspStreamReader &reader)
{
    char snippet[kErrorSnippetMaxBytes + 1]{};
    size_t snippet_len = 0;

    if (reader.seek_to(start)) {
        size_t max_len = kErrorSnippetMaxBytes;
        if (end > start && (end - start) < max_len) {
            max_len = end - start;
        }
        if (max_len > 0) {
            snippet_len = reader.readBytes(snippet, max_len);
        }
        snippet[snippet_len] = '\0';
    }

    ESP_LOGE(TAG,
        "JSONL error in '%s' record %u at byte %u..%u: %s. Near: '%s'",
        source_name ? source_name : "<stream>",
        static_cast<unsigned>(record_num),
        static_cast<unsigned>(start),
        static_cast<unsigned>(end),
        error.c_str(),
        snippet);
}

/**
 * @brief Parses at most one JSONL record from the top frame and dispatches it.
 * @param ctx Parse context passed to record handlers.
 * @return `true` if another record may follow in the top frame, `false` on EOF or error.
 */
bool HaspParser::step_top_frame(HaspParseContext &ctx)
{
    if (_stream_stack.empty()) {
        return false;
    }

    StreamFrame &frame = _stream_stack.back();
    if (!frame.reader) {
        return false;
    }

    validate_page(ctx);
    frame.doc.clear();  // Document for next JSONL line

    const size_t start = frame.reader->position();
    const DeserializationError err = deserializeJson(frame.doc, *frame.reader);
    const size_t end = frame.reader->position();

    if (err == DeserializationError::Ok) {
        frame.parsed++;
        const char *topic = frame.topic_override ? frame.topic_override : frame.msg.get_topic();
        _parent.parse_json_variant(topic, frame.doc.as<JsonVariantConst>(), ctx);
        return true;  // more records to come
    }

    if (err == DeserializationError::EmptyInput) {
        return false;  // no more records
    }

    log_jsonl_error(frame.source_name, frame.parsed + 1, start, end, err, *frame.reader);
    return false;
}

/**
 * @brief Advances active and queued streams within message and time budgets.
 *
 * Must only be called from the LVGL thread (e.g., from `Hasp::timer_callback`).
 * Dequeues a new message only when `_stream_stack` is empty, parses at most one
 * JSONL record per step, validates `context.current_page` across frame transitions
 * and yields, and returns early when `time_budget_us` elapses.
 *
 * @param max_messages Maximum top-level streams completed during a single tick.
 * @param time_budget_us Microsecond budget per tick (`<= 0` disables time slicing).
 * @param ctx Parse context containing LVGL lock state and `current_page`.
 */
void HaspParser::process_messages(uint32_t max_messages, int64_t time_budget_us, HaspParseContext &ctx)
{
    const int64_t start_us = esp_timer_get_time();
    const int64_t deadline_us = (time_budget_us > 0) ? (start_us + time_budget_us) : 0;
    uint32_t completed_top_streams = 0;

    validate_page(ctx);

    if (_stream_stack.size() > 0) {
        ESP_LOGW(TAG,
            "tick start: max_msg=%u budget_us=%lld stack_depth=%u queued=%u",
            static_cast<unsigned>(max_messages),
            static_cast<long long>(time_budget_us),
            static_cast<unsigned>(_stream_stack.size()),
            static_cast<unsigned>(_queue ? uxQueueMessagesWaiting(_queue) : 0));
    }

    while (true) {
        if (_stream_stack.empty()) {
            if (completed_top_streams >= max_messages) {
                ESP_LOGW(TAG, "tick stop: reached max_messages=%u", static_cast<unsigned>(max_messages));
                break;
            }
            if (!dequeue_next_message(ctx)) {
                break;
            }
        }

        while (!_stream_stack.empty()) {
            const bool has_more = step_top_frame(ctx);
            if (!has_more) {
                const bool was_root = (_stream_stack.size() == 1);
                pop_frame(ctx);
                if (was_root) {
                    completed_top_streams++;
                    ESP_LOGW(TAG,
                        "tick: completed root stream (%u/%u)",
                        static_cast<unsigned>(completed_top_streams),
                        static_cast<unsigned>(max_messages));
                    break;
                }
                continue;
            }

            if (deadline_us > 0 && esp_timer_get_time() >= deadline_us) {
                validate_page(ctx);
                ESP_LOGW(TAG,
                    "tick yield: time budget exceeded (elapsed_us=%lld, stack_depth=%u)",
                    static_cast<long long>(esp_timer_get_time() - start_us),
                    static_cast<unsigned>(_stream_stack.size()));
                return;
            }
        }
    }

    if (_stream_stack.size() > 0) {
        ESP_LOGW(TAG,
            "tick end: completed=%u elapsed_us=%lld stack_depth=%u",
            static_cast<unsigned>(completed_top_streams),
            static_cast<long long>(esp_timer_get_time() - start_us),
            static_cast<unsigned>(_stream_stack.size()));
    }
}

/** @brief Releases reader, topic copy, JSON document, and message ownership. */
void HaspParser::StreamFrame::release()
{
    reader.reset();
    if (topic_override) {
        heap_caps_free(topic_override);
        topic_override = nullptr;
    }
    doc.clear();
    msg.release();
    source_name = nullptr;
    file_path.clear();
    parsed = 0;
}

/** @brief Drains and releases all remaining messages currently in `_queue`. */
void HaspParser::drain_queue()
{
    if (!_queue) {
        return;
    }

    HaspMessage msg{};
    while (xQueueReceive(_queue, &msg, 0) == pdTRUE) {
        msg.release();
    }
}

/** @brief Clears all active stack frames, drains queued messages, and deletes `_queue`. */
void HaspParser::clear()
{
    while (!_stream_stack.empty()) {
        _stream_stack.back().release();
        _stream_stack.pop_back();
    }

    drain_queue();

    if (_queue) {
        vQueueDelete(_queue);
        _queue = nullptr;
    }
}