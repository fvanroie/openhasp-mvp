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
        Ok,            //!< Chunk accepted and appended (or stream started/refreshed).
        Overflow,      //!< Appending chunk would exceed allocated capacity; stream was aborted.
        AllocFailed,   //!< PSRAM or heap allocation failed when starting a stream.
        InvalidInput,  //!< Invalid chunk pointer or length (exceeds `HaspMessage::kMaxPayloadBytes`).
        Timeout,       //!< Stream timeout exceeded.
    };

    /**
     * @brief Constructs a message builder and chunk reassembler.
     * @param source Default `MessageSource` tag applied to constructed or finalized messages.
     * @param max_chunk_bytes The maximum reassembly buffer capacity, excluding the null terminator.
     *        (clamped to `HaspMessage::kMaxPayloadBytes`).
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

    /** @brief Destroys the writer and releases any active reassembly buffers. */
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
     * @brief Returns the maximum payload bytes the active buffer can hold.
     *
     * Excludes the additional byte allocated for the null terminator.
     *
     * @return Payload capacity in bytes, or zero when inactive.
     */
    size_t capacity() const
    {
        return _capacity;
    }

    /**
     * @brief Indicates whether the active stream has completed.
     * @return `true` if the stream is complete, `false` otherwise.
     */
    bool is_complete() const
    {
        return _active && _len == _capacity;
    }

    /**
     * @brief Returns the current payload bytes in the active buffer.
     *
     * Excludes the additional byte allocated for the null terminator.
     *
     * @return Current payload length in bytes, or zero when empty.
     */
    size_t length() const
    {
        return _len;
    }

    /**
     * @brief Builds a message containing a non-owned (static) text payload.
     *
     * Releases any resources currently owned by out before building.
     * The payload is attached without copying and must remain valid for the
     * lifetime of the message. The optional topic can be copied or attached
     * as a non-owned pointer.
     *
     * @param out Destination message; existing contents are released first.
     * @param topic Optional topic or route string.
     * @param txt Null-terminated text payload (must not be nullptr).
     * @param copy_topic_str True to copy the topic; false to attach it non-owned.
     * @return True on success, false if txt is null or topic allocation fails.
     *         On failure, out is left empty.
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
     * @brief Builds a message containing a copied text payload.
     *
     * Releases any resources currently owned by out before building.
     * On success, out owns the copied payload and optionally the copied topic.
     *
     * @param out Destination message; existing contents are released first.
     * @param topic Optional topic or route string.
     * @param txt Null-terminated text payload.
     * @param copy_topic_str True to copy the topic; false to attach it non-owned.
     * @param prefer_psram Prefer PSRAM for payload allocation.
     * @return True on success, false on invalid input or allocation failure.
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
     * @brief Builds a message containing a copied binary payload.
     *
     * Releases any resources currently owned by out before building.
     * The payload is copied into newly allocated memory, preferring PSRAM
     * when requested. On success, out owns the copied payload and optionally
     * the copied topic.
     *
     * @param out Destination message; existing contents are released first.
     * @param topic Optional topic or route string.
     * @param bytes Source binary data (may be nullptr only when size is zero).
     * @param size Number of payload bytes to copy (must not exceed kMaxPayloadBytes).
     * @param copy_topic_str True to copy the topic; false to attach it non-owned.
     * @param prefer_psram Prefer PSRAM before internal 8-bit RAM for payload allocation.
     * @return True on success, false on invalid input, oversized payload, or allocation
     *         failure. On failure, out is left empty.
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
     * @brief Appends a chunk to the active stream, starting a new stream if needed.
     *
     * Resets an in-progress stream when its idle timeout expires.
     * Reserves one trailing byte for '\0' in the reassembly buffer.
     *
     * @param topic_if_first Topic or URI recorded when starting a new stream.
     * @param topic_len Length of the topic string.
     * @param chunk Incoming chunk data (may be nullptr only when chunk_len is zero).
     * @param chunk_len Number of bytes to append.
     * @param now_ms Current monotonic time in milliseconds.
     * @return Ok on success, Overflow if capacity is exceeded, AllocFailed if
     *         allocation fails, or InvalidInput for an invalid chunk pointer.
     */
    AppendStatus append_chunk(const char *topic_if_first,
        int topic_len,
        const char *chunk,
        int chunk_len,
        int offset,
        int total_len,
        uint32_t now_ms)
    {
        // Input validation: negative lengths, null chunk pointer with non-zero length, and offset/length
        // consistency checks. Also ensure that the topic pointer is valid when starting a new stream.
        if (offset < 0 || total_len < 0 || topic_len < 0 || chunk_len < 0 || (!chunk && chunk_len > 0) ||
            (!topic_if_first && topic_len > 0) || (offset > total_len || chunk_len > total_len - offset)) {
            return AppendStatus::InvalidInput;
        }

        if (_active) {
            // Check for stream timeout and reset if exceeded.
            if (/* _active && */ (now_ms - _last_rx_ms) > _timeout_ms) {
                ESP_LOGW(_tag,
                    "[%s] Chunk stream timed out after %u ms; resetting",
                    message_source_name(_source),
                    static_cast<unsigned>(now_ms - _last_rx_ms));
                abort_stream();
                return AppendStatus::Timeout;
            }

            // Validate that the total length hasn't changed mid-stream.
            if (/* _active && */ static_cast<size_t>(total_len) != _capacity) {
                ESP_LOGE(_tag, "[%s] MQTT total length changed during stream", message_source_name(_source));
                abort_stream();
                return AppendStatus::InvalidInput;
            }

            // Ensure that the stream is not already complete before appending more data.
            if (/* _active && */ is_complete()) {
                ESP_LOGE(_tag, "[%s] MQTT stream is already complete", message_source_name(_source));
                abort_stream();
                return AppendStatus::InvalidInput;
            }

        } else {
            // Start a new stream as no active stream exists.
            AppendStatus status = start_stream(topic_if_first, topic_len, total_len);
            if (status != AppendStatus::Ok) {
                return status;
            }
        }

        // Validate that the incoming chunk offset matches the current length of the assembled stream.
        if (offset != _len) {
            ESP_LOGW(_tag,
                "[%s] Unexpected chunk offset %u (expected %u)",
                message_source_name(_source),
                static_cast<unsigned>(offset),
                static_cast<unsigned>(_len));

            return AppendStatus::InvalidInput;
        }

        // Append the chunk to the active stream, ensuring that it does not exceed the allocated capacity.
        if (chunk_len > 0) {
            // Reserve one byte for the null terminator.
            if (_len > _capacity || static_cast<size_t>(chunk_len) > (_capacity - _len)) {
                ESP_LOGE(_tag,
                    "[%s] Chunk overflow (%u + %u > %u); aborting",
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
     * @brief Finalizes the active chunked stream and transfers its buffers to out_msg.
     *
     * Transfers ownership of the assembled payload and optional topic from
     * this writer to the destination message. The writer relinquishes ownership
     * before the destination is populated.
     *
     * The destination's existing resources are released first.
     *
     * If payload attachment fails, both detached buffers are freed locally.
     *
     * @param out_msg Destination message that takes ownership of the buffers.
     * @return True if successfully finalized; false if no active stream exists
     *         or payload attachment fails.
     */
    bool finalize_chunked(HaspMessage &out_msg)
    {
        if (!_active || !_buf) {
            abort_stream();
            return false;
        }

        char *payload = _buf;
        char *topic = _topic;
        const size_t len = _len;

        // Relinquish ownership before transferring the buffers.
        _buf = nullptr;
        _topic = nullptr;
        _len = 0;
        _capacity = 0;
        _last_rx_ms = 0;
        _active = false;

        out_msg.release();
        out_msg.set_source(_source);

        if (!out_msg.set_msg_ptr(payload, len, true)) {
            heap_caps_free(payload);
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
    size_t _capacity = 0;  // Total expected payload length, excluding the null terminator.
    uint32_t _last_rx_ms = 0;
    bool _active = false;

    /**
     * @brief Starts a new message reassembly stream.
     *
     * Allocates a payload buffer with room for exactly `_capacity` payload
     * bytes plus one trailing null terminator.
     *
     * Attempts PSRAM allocation first when enabled, falling back to internal
     * 8-bit RAM and limiting payload capacity to `_max_internal_bytes`.
     *
     * Copies the optional topic using its explicit length, without assuming
     * the source is null-terminated.
     *
     * @param topic_str Topic data pointer (may be nullptr when topic_len is zero).
     * @param topic_len Topic length in bytes, excluding the null terminator.
     * @return OK required allocations succeed, false otherwise.
     *
     * @note The writer owns the allocated buffers until abort_stream() or
     *       finalize_chunked() transfers their ownership.
     */
    AppendStatus start_stream(const char *topic_str, int topic_len, int total_len)
    {
        abort_stream();

        if (total_len < 0 || static_cast<size_t>(total_len) > _max_bytes || topic_len < 0 ||
            (!topic_str && topic_len > 0)) {
            return AppendStatus::InvalidInput;
        }

        bool used_psram = false;
        // Allocate configured payload capacity plus null terminator.
        _capacity = total_len;

        if (_prefer_psram) {
            _buf = static_cast<char *>(heap_caps_malloc(_capacity + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
            used_psram = (_buf != nullptr);
        }

        // Fall back to internal RAM if PSRAM is unavailable.
        if (!_buf) {
            if (_max_internal_bytes > 0) {
                if (_capacity > _max_internal_bytes) {
                    return AppendStatus::AllocFailed;  // Requested capacity exceeds configured internal RAM limit.
                }
            }

            _buf = static_cast<char *>(heap_caps_malloc(_capacity + 1, MALLOC_CAP_8BIT));
        }

        if (!_buf) {
            ESP_LOGE(_tag,
                "[%s] Failed to allocate %u-byte reassembly buffer",
                message_source_name(_source),
                static_cast<unsigned>(_capacity + 1));
            _capacity = 0;
            return AppendStatus::AllocFailed;
        }

        _buf[0] = '\0';

        // Copy optional topic using its explicit length.
        if (topic_len > 0) {
            const size_t tlen = static_cast<size_t>(topic_len);

            const uint32_t caps = used_psram ? (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) : MALLOC_CAP_8BIT;

            _topic = static_cast<char *>(heap_caps_malloc(tlen + 1, caps));

            if (!_topic && used_psram) {
                _topic = static_cast<char *>(heap_caps_malloc(tlen + 1, MALLOC_CAP_8BIT));
            }

            if (!_topic) {
                heap_caps_free(_buf);
                _buf = nullptr;
                _capacity = 0;
                return AppendStatus::AllocFailed;
            }

            std::memcpy(_topic, topic_str, tlen);
            _topic[tlen] = '\0';
        }

        _len = 0;
        _active = true;

        return AppendStatus::Ok;
    }
};