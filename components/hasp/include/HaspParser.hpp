#pragma once

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "lvgl.h"
#include <ArduinoJson.h>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "utils/HaspMessage.hpp"
#include "utils/HaspParseContext.hpp"
#include "utils/HaspStreamReader.hpp"

class Hasp;
struct HaspParseContext;

/**
 * @brief Queue-gated, interruptible JSONL stream parser driven from the LVGL thread.
 *
 * `enqueue()` and `high_water_mark()` are the only public entry points. External
 * callers cannot invoke parsing or stack operations directly, ensuring all JSONL
 * records and nested LVFS files flow through the thread-safe queue and time-sliced
 * `process_messages()` loop on the LVGL thread.
 */
class HaspParser {
  public:
    /**
     * @brief Constructs a parser bound to its parent `Hasp` orchestrator.
     * @param parent Owning `Hasp` instance used for record dispatch and context access.
     */
    explicit HaspParser(Hasp &parent);

    /** @brief Destroys the parser and releases all active frames and queued messages. */
    ~HaspParser();

    HaspParser(const HaspParser &) = delete;
    HaspParser &operator=(const HaspParser &) = delete;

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
    bool enqueue(HaspMessage &msg);

    /**
     * @brief Returns the highest queue occupancy observed since initialization.
     * @return Peak number of waiting messages in `_queue`.
     */
    UBaseType_t high_water_mark() const
    {
        return _high_water_mark.load(std::memory_order_acquire);
    }

  private:
    friend class Hasp;
    Hasp &_parent;
    HaspLvglParseContext _context;

    /** @brief Maximum simultaneous nested stream frames (message + nested files). */
    static constexpr size_t kMaxStreamDepth = 8;

    /** @brief Maximum bytes captured in error snippets around a failed JSONL record. */
    static constexpr size_t kErrorSnippetMaxBytes = 128;

    /**
     * @brief Single active stream frame on the LIFO parsing stack.
     *
     * Represents either a dequeued `HaspMessage` or a nested LVFS file stream.
     * Owns the active `HaspStreamReader`, reusable `JsonDocument`, and optional topic copy.
     */
    struct StreamFrame
    {
        HaspMessage msg{};
        std::unique_ptr<HaspStreamReader> reader;
        char *topic_override = nullptr;
        const char *source_name = nullptr;
        std::string file_path;
        JsonDocument doc{};
        size_t parsed = 0;

        /** @brief Releases reader, topic copy, JSON document, and message ownership. */
        void release();
    };

    /**
     * @brief Allocates the FreeRTOS ingress queue and resets high-water tracking.
     * @param queue_length Maximum number of `HaspMessage` entries in the queue.
     */
    void init(size_t queue_length);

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
     * @param context Parse context containing LVGL lock state and `current_page`.
     */
    void process_messages(uint32_t max_messages, int64_t time_budget_us, HaspParseContext &ctx);

    /**
     * @brief Pushes a nested LVFS JSONL file onto the active stack if safe to open.
     *
     * Rejects empty paths, stack overflow (`kMaxStreamDepth`), circular active inclusions
     * (`is_file_on_stack()`), and files that fail `lv_fs_open()`.
     *
     * @param path Canonical LVFS file path to stream.
     * @param topic Optional topic override inherited by records in the file.
     * @param context Parse context validated across the frame push.
     * @return `true` if the file stream was opened and pushed, `false` otherwise.
     */
    bool push_lvfs_file(const char *path, const char *topic, HaspParseContext &ctx);

    /** @brief Clears all active stack frames, drains queued messages, and deletes `_queue`. */
    void clear();

    /**
     * @brief Checks whether `path` is currently open anywhere on `_stream_stack`.
     * @param path Canonical file path to check.
     * @return `true` if `path` is already active on the stack, `false` otherwise.
     */
    bool is_file_on_stack(const char *path) const;

    /**
     * @brief Validates `context.current_page` against live LVGL state.
     * @param context Parse context whose `current_page` pointer is checked.
     */
    void validate_page(HaspParseContext &ctx) const;

    /**
     * @brief Pushes a prepared `StreamFrame` onto `_stream_stack` and validates `context`.
     * @param frame Frame moved onto the stack; released if rejected.
     * @param context Parse context associated with the transition.
     * @return `true` if pushed, `false` if invalid or at max depth.
     */
    bool push_frame(StreamFrame &&frame, HaspParseContext &ctx);

    /**
     * @brief Pops the top `StreamFrame` from `_stream_stack` and validates `context`.
     * @param context Parse context associated with returning to the outer stream.
     */
    void pop_frame(HaspParseContext &ctx);

    /**
     * @brief Attempts to dequeue one `HaspMessage` when `_stream_stack` is empty.
     * @param context Parse context associated with the new stream.
     * @return `true` if a new message frame was pushed, `false` if queue empty or busy.
     */
    bool dequeue_next_message(HaspParseContext &ctx);

    /**
     * @brief Parses at most one JSONL record from the top frame and dispatches it.
     * @param context Parse context passed to record handlers.
     * @return `true` if another record may follow in the top frame, `false` on EOF or error.
     */
    bool step_top_frame(HaspParseContext &ctx);

    /** @brief Drains and releases all remaining messages currently in `_queue`. */
    void drain_queue();

    /** @brief Updates `_high_water_mark` if current queue depth exceeds prior peak. */
    void update_high_water_mark();

    /**
     * @brief Logs a JSONL parse error with record index, byte range, and bounded snippet.
     * @param source_name Source label (file path or message source).
     * @param record_num One-based record counter within the current stream.
     * @param start Byte offset where `deserializeJson` began.
     * @param end Byte offset where `deserializeJson` stopped.
     * @param error ArduinoJson deserialization error code.
     * @param reader Active stream reader used to seek and read a short snippet.
     */
    static void log_jsonl_error(const char *source_name,
        size_t record_num,
        size_t start,
        size_t end,
        DeserializationError error,
        HaspStreamReader &reader);

    static constexpr uint32_t TIMER_PERIOD_MS = 10;
    static constexpr uint32_t MAX_MESSAGES_PER_TICK = 2;
    static void timer_callback(lv_timer_t *timer);

    QueueHandle_t _queue = nullptr;
    lv_timer_t *_timer = nullptr;
    std::atomic<UBaseType_t> _high_water_mark{ 0 };
    std::vector<StreamFrame> _stream_stack;
};