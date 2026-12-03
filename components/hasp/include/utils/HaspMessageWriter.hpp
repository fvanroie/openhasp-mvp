#pragma once

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "utils/HaspMessage.hpp"
#include <cstdint>
#include <cstdlib>
#include <cstring>

/**
 * @brief Builds `HaspMessage` instances and reassembles chunked payloads in PSRAM.
 *
 * Keeps chunk assembly bookkeeping (`_buf`, `_topic`, `_len`, `_capacity`, and stream idle
 * timeout) out of `HaspMessage` so queued messages stay compact. When a chunked stream finishes,
 * `finalize_chunked()` transfers ownership of the assembled PSRAM payload and saved topic into
 * a `HaspMessage` ready for staged FreeRTOS queue dispatch.
 *
 * Non-copyable because it manages active PSRAM allocations and stream state.
 */
class HaspMessageWriter {
  public:
    /** @brief Outcome status returned by `append_chunk()`. */
    enum class AppendStatus : uint8_t {
        Ok,           //!< Chunk accepted and appended (or stream started/refreshed).
        Overflow,     //!< Appending chunk would exceed allocated capacity; stream was aborted.
        AllocFailed,  //!< PSRAM or heap allocation failed when starting a stream.
    };

    /**
     * @brief Constructs a message builder and chunk reassembler.
     * @param source Default `MessageSource` tag applied to constructed or finalized messages.
     * @param max_chunk_bytes Maximum buffer capacity allocated per chunked stream (clamped to
     *        `HaspMessage::kMaxPayloadBytes`).
     * @param stream_timeout_ms Maximum idle duration between chunks before an active stream resets.
     * @param log_tag ESP-IDF log tag emitted on stream timeouts, overflows, and allocation errors.
     * @param prefer_psram `true` to attempt PSRAM allocation first and fall back to internal RAM.
     * @param max_internal_bytes Cap applied when falling back to internal 8-bit RAM (when PSRAM
     *        is unavailable or full); `0` uses `max_chunk_bytes` directly.
     */
    explicit HaspMessageWriter(MessageSource source = MessageSource::None,
        size_t max_chunk_bytes = 128 * 1024,
        uint32_t stream_timeout_ms = 2000,
        const char *log_tag = "HASP_WRITER",
        bool prefer_psram = true,
        size_t max_internal_bytes = 32 * 1024)
        : _source(source),
          _max_bytes(max_chunk_bytes > HaspMessage::kMaxPayloadBytes ? HaspMessage::kMaxPayloadBytes : max_chunk_bytes),
          _max_internal_bytes(
              max_internal_bytes > HaspMessage::kMaxPayloadBytes ? HaspMessage::kMaxPayloadBytes : max_internal_bytes),
          _timeout_ms(stream_timeout_ms), _prefer_psram(prefer_psram), _tag(log_tag)
    {}

    /** @brief Destroys the constructor and frees any active PSRAM reassembly buffers. */
    ~HaspMessageWriter()
    {
        abort_stream();
    }

    HaspMessageWriter(const HaspMessageWriter &) = delete;
    HaspMessageWriter &operator=(const HaspMessageWriter &) = delete;

    /**
     * @brief Sets the default `MessageSource` applied to subsequent messages.
     * @param source Message source enum value to assign.
     */
    void set_source(MessageSource source)
    {
        _source = source;
    }

    /**
     * @brief Returns the configured default `MessageSource`.
     * @return Current message source enum value.
     */
    MessageSource get_source() const
    {
        return _source;
    }

    /**
     * @brief Indicates whether a chunked reassembly stream is currently active.
     * @return `true` if a reassembly buffer is open, `false` otherwise.
     */
    bool is_assembling() const
    {
        return _active;
    }

    /**
     * @brief Returns the number of payload bytes currently written into the active stream.
     * @return Assembled byte count (`0` when no stream is active).
     */
    size_t assembled_bytes() const
    {
        return _len;
    }

    /**
     * @brief Returns the total capacity in bytes allocated for the active stream buffer.
     * @return Allocated buffer capacity (`0` when no stream is active).
     */
    size_t assembled_capacity() const
    {
        return _capacity;
    }

    /**
     * @brief Populates `out` with a non-owned (static/flash) text message.
     * @param out Destination message (released first if it already holds resources).
     * @param topic Optional topic or route string.
     * @param txt Null-terminated text payload pointer whose lifetime outlives `out`.
     * @param copy_topic_str `true` to copy `topic` into heap memory, `false` to keep it static.
     * @return `true` on success, `false` if topic allocation or payload length check fails.
     */
    bool build_static_txt(HaspMessage &out, const char *topic, const char *txt, bool copy_topic_str = false)
    {
        out.release();
        out.set_source(_source);
        if (topic) {
            if (copy_topic_str) {
                if (!out.copy_topic(topic)) {
                    out.release();
                    return false;
                }
            } else {
                out.static_topic(topic);
            }
        }
        if (!out.static_msg_txt(txt)) {
            out.release();
            return false;
        }
        return true;
    }

    /**
     * @brief Populates `out` with a copied text payload (preferring PSRAM) and optional topic.
     * @param out Destination message (released first if it already holds resources).
     * @param topic Optional topic or route string.
     * @param txt Null-terminated text payload to copy.
     * @param copy_topic_str `true` to copy `topic` onto heap, `false` to attach as static.
     * @param prefer_psram `true` to allocate the payload in PSRAM before internal 8-bit RAM.
     * @return `true` on success, `false` if `txt` is null, too large, or allocation fails.
     */
    bool build_copied_txt(
        HaspMessage &out, const char *topic, const char *txt, bool copy_topic_str = true, bool prefer_psram = true)
    {
        out.release();
        out.set_source(_source);
        if (topic) {
            if (copy_topic_str) {
                if (!out.copy_topic(topic)) {
                    out.release();
                    return false;
                }
            } else {
                out.static_topic(topic);
            }
        }
        if (!out.copy_msg_txt(txt, prefer_psram)) {
            out.release();
            return false;
        }
        return true;
    }

    /**
     * @brief Populates `out` with a copied binary payload (preferring PSRAM) and optional topic.
     * @param out Destination message (released first if it already holds resources).
     * @param topic Optional topic or route string.
     * @param bytes Source binary data pointer.
     * @param size Number of payload bytes to copy.
     * @param copy_topic_str `true` to copy `topic` onto heap, `false` to attach as static.
     * @param prefer_psram `true` to allocate the payload in PSRAM before internal 8-bit RAM.
     * @return `true` on success, `false` on invalid pointer/size, oversized payload, or OOM.
     */
    bool build_copied_bin(HaspMessage &out,
        const char *topic,
        const void *bytes,
        size_t size,
        bool copy_topic_str = true,
        bool prefer_psram = true)
    {
        out.release();
        out.set_source(_source);
        if (topic) {
            if (copy_topic_str) {
                if (!out.copy_topic(topic)) {
                    out.release();
                    return false;
                }
            } else {
                out.static_topic(topic);
            }
        }
        if (!out.copy_msg_bin(bytes, size, prefer_psram)) {
            out.release();
            return false;
        }
        return true;
    }

    /**
     * @brief Appends a chunk to the active PSRAM stream, starting a new stream if needed.
     *
     * Resets an in-progress stream automatically if `(now_ms - _last_rx_ms) > _timeout_ms`.
     * Reserves one trailing byte for `'\0'` so finalized text payloads remain null-terminated.
     *
     * @param topic_if_first Topic or URI recorded when starting a new stream (ignored after start).
     * @param chunk Pointer to incoming chunk bytes (may be `nullptr` when `chunk_len == 0`).
     * @param chunk_len Number of bytes in `chunk` to append.
     * @param now_ms Current monotonic time in milliseconds.
     * @return `AppendStatus::Ok` on success, `Overflow` if capacity is exceeded, or `AllocFailed`
     *         if starting the stream fails.
     */
    AppendStatus append_chunk(const char *topic_if_first, const char *chunk, size_t chunk_len, uint32_t now_ms)
    {
        if (_active && (now_ms - _last_rx_ms) > _timeout_ms) {
            ESP_LOGW(_tag,
                "[%s] Chunk stream timed out after %u ms; resetting",
                message_source_name(_source),
                static_cast<unsigned>(now_ms - _last_rx_ms));
            abort_stream();
        }

        if (!_active && !start_stream(topic_if_first)) {
            return AppendStatus::AllocFailed;
        }

        if (chunk && chunk_len > 0) {
            // Reserve 1 byte for '\0'.
            if (_len + chunk_len + 1 > _capacity) {
                ESP_LOGE(_tag,
                    "[%s] Chunk overflow (%u + %u + 1 > %u); aborting",
                    message_source_name(_source),
                    static_cast<unsigned>(_len),
                    static_cast<unsigned>(chunk_len),
                    static_cast<unsigned>(_capacity));
                abort_stream();
                return AppendStatus::Overflow;
            }
            std::memcpy(_buf + _len, chunk, chunk_len);
            _len += chunk_len;
            _buf[_len] = '\0';
        }

        _last_rx_ms = now_ms;
        return AppendStatus::Ok;
    }

    /**
     * @brief Finalizes the active chunked stream and hands buffer ownership to `out_msg`.
     * @param out_msg Target message that takes ownership of the PSRAM payload and saved topic.
     * @return `true` if a stream was finalized into `out_msg`, `false` if no active stream exists
     *         or payload handoff fails.
     */
    bool finalize_chunked(HaspMessage &out_msg)
    {
        if (!_active || !_buf) {
            abort_stream();
            return false;
        }

        char *payload = _buf;
        const size_t len = _len;
        char *topic = _topic;

        _buf = nullptr;
        _topic = nullptr;
        _len = 0;
        _capacity = 0;
        _active = false;

        out_msg.release();
        out_msg.set_source(_source);
        if (!out_msg.set_msg_ptr(payload, len, true)) {
            if (topic) {
                heap_caps_free(topic);
            }
            out_msg.release();
            return false;
        }
        if (topic) {
            out_msg.set_topic_ptr(topic, true);
        }
        return true;
    }

    /**
     * @brief Aborts any active chunked stream, frees its buffers, and resets assembly state.
     */
    void abort_stream()
    {
        if (_buf) {
            heap_caps_free(_buf);
            _buf = nullptr;
        }
        if (_topic) {
            heap_caps_free(_topic);
            _topic = nullptr;
        }
        _len = 0;
        _capacity = 0;
        _last_rx_ms = 0;
        _active = false;
    }

  private:
    MessageSource _source;
    size_t _max_bytes;
    size_t _max_internal_bytes;
    uint32_t _timeout_ms;
    bool _prefer_psram;
    const char *_tag;

    char *_buf = nullptr;
    char *_topic = nullptr;
    size_t _len = 0;
    size_t _capacity = 0;
    uint32_t _last_rx_ms = 0;
    bool _active = false;

    bool start_stream(const char *topic_str)
    {
        abort_stream();

        size_t alloc_size = _max_bytes;
        bool used_psram = false;

        if (_prefer_psram && alloc_size > 0) {
            _buf = static_cast<char *>(heap_caps_malloc(alloc_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
            if (_buf) {
                used_psram = true;
            }
        }

        if (!_buf) {
            if (_max_internal_bytes > 0 && alloc_size > _max_internal_bytes) {
                alloc_size = _max_internal_bytes;
            }
            if (alloc_size > 0) {
                _buf = static_cast<char *>(heap_caps_malloc(alloc_size, MALLOC_CAP_8BIT));
            }
        }

        if (!_buf) {
            ESP_LOGE(_tag,
                "[%s] Failed to allocate %u-byte reassembly buffer (PSRAM & internal)",
                message_source_name(_source),
                static_cast<unsigned>(alloc_size));
            return false;
        }

        _buf[0] = '\0';

        if (topic_str && *topic_str) {
            const size_t tlen = std::strlen(topic_str) + 1;
            _topic = static_cast<char *>(
                heap_caps_malloc(tlen, used_psram ? (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) : MALLOC_CAP_8BIT));
            if (!_topic && used_psram) {
                _topic = static_cast<char *>(heap_caps_malloc(tlen, MALLOC_CAP_8BIT));
            }
            if (!_topic) {
                heap_caps_free(_buf);
                _buf = nullptr;
                return false;
            }
            std::memcpy(_topic, topic_str, tlen);
        }

        _capacity = alloc_size;
        _len = 0;
        _active = true;
        return true;
    }
};