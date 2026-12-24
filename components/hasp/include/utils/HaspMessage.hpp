#pragma once

#include "esp_heap_caps.h"
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <type_traits>

/**
 * @brief Transport origin of a HaspMessage stored in the 4-bit `_source` field.
 */
enum class MessageSource : uint8_t {
    None = 0,  //!< Unspecified or cleared source.
    Mqtt = 1,  //!< Received from the MQTT transport.
    Hasp = 2,  //!< Internal openHASP dispatch or command source.
    Http = 3,  //!< Received over HTTP.
    Ws = 4,    //!< Received over WebSocket.
};

/**
 * @brief Returns a short uppercase label for a `MessageSource` value.
 * @param src Source enum value to format.
 * @return Null-terminated static string label (`"MQTT"`, `"HASP"`, `"HTTP"`, `"WS"`, or `"NONE"`).
 */
inline const char *message_source_name(MessageSource src)
{
    switch (src) {
        case MessageSource::Mqtt:
            return "MQTT";
        case MessageSource::Hasp:
            return "HASP";
        case MessageSource::Http:
            return "HTTP";
        case MessageSource::Ws:
            return "WS";
        default:
            return "NONE";
    }
}

/**
 * @brief Compact, trivially copyable message envelope passed by value through FreeRTOS queues.
 *
 * Uses unsigned C++ bit-fields to keep payload length below 1 MB (`20` bits), ownership flags
 * (`1` bit each), and transport source (`4` bits) inside a single `uint32_t` alongside two
 * pointers (`12` bytes total on 32-bit ESP32).
 */
class HaspMessage {
  public:
    /** @brief Maximum supported payload size in bytes (`1 MB - 1` byte, fitting in 20 bits). */
    static constexpr size_t kMaxPayloadBytes = (1U << 20) - 1U;

    /** @brief Constructs an empty message with null pointers and `MessageSource::None`. */
    HaspMessage() = default;

    /**
     * @brief Sets the origin transport/subsystem tag.
     * @param src Message source to record (clamped to 4 bits, `0..15`).
     */
    void set_source(MessageSource src)
    {
        _source = static_cast<uint32_t>(src) & 0x0FU;
    }

    /**
     * @brief Returns the stored `MessageSource` tag.
     * @return Message source enum value.
     */
    MessageSource get_source() const
    {
        return static_cast<MessageSource>(_source);
    }

    /**
     * @brief Returns a human-readable string name for the stored `MessageSource`.
     * @return Static string name of the message source.
     */
    const char *get_source_name() const
    {
        return message_source_name(get_source());
    }

    /**
     * @brief Attaches a non-owned topic string without freeing it.
     * @param str Null-terminated topic string whose lifetime outlives the message.
     */
    void static_topic(const char *str)
    {
        free_topic();
        _topic = const_cast<char *>(str);
        _free_topic = 0U;
    }

    /**
     * @brief Allocates and copies a null-terminated topic string into heap.
     * @param str Null-terminated source topic string.
     * @return `true` if copied successfully, `false` if `str` is null or allocation fails.
     */
    bool copy_topic(const char *str)
    {
        free_topic();
        if (!str) {
            return false;
        }
        const size_t n = std::strlen(str) + 1;
        char *buf = alloc_buffer(n, false);
        if (!buf) {
            return false;
        }
        std::memcpy(buf, str, n);
        _topic = buf;
        _free_topic = 1U;
        return true;
    }

    /**
     * @brief Assigns an existing topic buffer, optionally taking ownership.
     *
     * Replaces the current topic pointer. Ownership transfers to this message
     * when owned is true. Otherwise, the caller retains responsibility for
     * the buffer lifetime.
     *
     * If ptr is the same pointer already stored, ownership is updated without
     * freeing the buffer.
     *
     * @param ptr Null-terminated topic buffer, or nullptr to clear the topic.
     * @param owned True to transfer ownership; release() will use heap_caps_free().
     */
    void set_topic_ptr(char *ptr, bool owned = true)
    {
        if (ptr != _topic) {
            free_topic();
            _topic = ptr;
        }

        _free_topic = (ptr && owned) ? 1U : 0U;
    }

    /**
     * @brief Attaches a non-owned binary payload buffer.
     *
     * Replaces the current payload without taking ownership of the supplied
     * memory. The caller must ensure that the buffer remains valid for the
     * lifetime of the message.
     *
     * A nullptr with zero length represents an empty payload.
     *
     * @param bytes Pointer to payload bytes (may be nullptr if size is zero).
     * @param size Payload length in bytes (must not exceed kMaxPayloadBytes).
     * @return True on success. On failure, the message remains unchanged.
     */
    bool static_msg_bin(const void *bytes, size_t size)
    {
        if (size > kMaxPayloadBytes || (!bytes && size > 0)) {
            return false;
        }

        char *ptr = const_cast<char *>(static_cast<const char *>(bytes));

        if (ptr != _payload) {
            free_payload();
            _payload = ptr;
        }

        _payload_len = ptr ? static_cast<uint32_t>(size) : 0U;
        _free_payload = 0U;

        return true;
    }

    /**
     * @brief Attaches a non-owned null-terminated text payload.
     *
     * The supplied string is not copied or freed. Its lifetime must exceed
     * the lifetime of the message or until the payload is replaced.
     *
     * @param str Null-terminated text string (must not exceed kMaxPayloadBytes).
     * @return True if attached successfully, false if str is null or too large.
     *         On failure, the message remains unchanged.
     */
    bool static_msg_txt(const char *str)
    {
        if (!str) {
            return false;
        }

        return static_msg_bin(str, std::strlen(str));
    }

    /**
     * @brief Allocates and copies a binary payload, preferring PSRAM.
     *
     * Allocates size + 1 bytes and appends a null terminator while preserving
     * the original binary payload length. The existing message is replaced
     * only after allocation and copying succeed.
     *
     * @param bytes Source data (may be nullptr only when size is zero).
     * @param size Number of payload bytes (must not exceed kMaxPayloadBytes).
     * @param prefer_psram Try PSRAM before internal RAM when true.
     * @return True on success. On failure, the existing message is unchanged.
     */
    bool copy_msg_bin(const void *bytes, size_t size, bool prefer_psram = true)
    {
        if (size > kMaxPayloadBytes || (!bytes && size > 0)) {
            return false;
        }

        char *buf = alloc_buffer(size + 1, prefer_psram);
        if (!buf) {
            return false;
        }

        if (size > 0) {
            std::memcpy(buf, bytes, size);
        }
        buf[size] = '\0';

        free_payload();

        _payload = buf;
        _payload_len = static_cast<uint32_t>(size);
        _free_payload = 1U;

        return true;
    }

    /**
     * @brief Allocates and copies a null-terminated text payload, preferring PSRAM.
     *
     * The existing payload is replaced only if allocation and copying succeed.
     * The allocated buffer includes a trailing null terminator and is owned
     * by this message.
     *
     * @param str Null-terminated source string (must not be nullptr).
     * @param prefer_psram Try PSRAM before internal RAM when true.
     * @return True on success, false if str is null, too large, or allocation
     *         fails. On failure, the existing payload remains unchanged.
     */
    bool copy_msg_txt(const char *str, bool prefer_psram = true)
    {
        if (!str) {
            return false;
        }

        return copy_msg_bin(str, std::strlen(str), prefer_psram);
    }

    /**
     * @brief Assigns an existing payload buffer, optionally taking ownership.
     *
     * Replaces the current payload pointer and length. Ownership transfers to
     * this message only when the operation succeeds and `owned` is true.
     *
     * If `ptr` is the same pointer already stored, its length and ownership
     * flag are updated without freeing the buffer.
     *
     * @param ptr Payload buffer pointer. May be nullptr only when size is zero.
     * @param size Payload length in bytes (must not exceed kMaxPayloadBytes).
     * @param owned True to transfer ownership; release() will use heap_caps_free().
     * @return True on success. On failure, the message remains unchanged and
     *         no ownership transfer occurs.
     */
    bool set_msg_ptr(char *ptr, size_t size, bool owned = true)
    {
        if (size > kMaxPayloadBytes || (!ptr && size > 0)) {
            return false;
        }

        if (ptr != _payload) {
            free_payload();
            _payload = ptr;
        }

        // if the same pointer was previously owned and you call this with owned=false,
        // ownership is deliberately relinquished. The caller must then take responsibility
        // for freeing it.
        _payload_len = ptr ? static_cast<uint32_t>(size) : 0U;
        _free_payload = (ptr && owned) ? 1U : 0U;

        return true;
    }

    /**
     * @brief Returns the associated topic pointer (may be `nullptr`).
     * @return Topic string pointer.
     */
    const char *get_topic() const
    {
        return _topic;
    }

    /**
     * @brief Returns a read-only pointer to the payload buffer (may be `nullptr`).
     * @return Payload data pointer.
     */
    const char *get_msg() const
    {
        return _payload;
    }

    /**
     * @brief Returns the stored payload length in bytes (`0` to `kMaxPayloadBytes`).
     * @return Payload size in bytes.
     */
    size_t get_msg_size() const
    {
        return static_cast<size_t>(_payload_len);
    }

    /**
     * @brief Releases all owned buffers and resets the message.
     *
     * Frees the topic and payload only when their respective ownership flags
     * are set. Non-owned buffers are never freed.
     * Safe to call repeatedly.
     */
    void release()
    {
        free_topic();
        free_payload();
        _source = 0U;
    }

    /**
     * @brief Detaches all buffers without freeing them.
     *
     * Clears all pointers, lengths, source and ownership flags. The memory
     * previously referenced by this message is left untouched.
     *
     * Use after transferring ownership of a trivially copied envelope to
     * another object or a successfully submitted FreeRTOS queue.
     * The receiving copy becomes responsible for releasing the buffers.
     */
    void detach()
    {
        _topic = nullptr;
        _payload = nullptr;
        _payload_len = 0U;
        _source = 0U;
        _free_topic = 0U;
        _free_payload = 0U;
    }

  private:
    char *_topic = nullptr;
    char *_payload = nullptr;
    uint32_t _payload_len : 20 = 0;
    uint32_t _reserved : 6 = 0;
    uint32_t _source : 4 = 0;
    uint32_t _free_topic : 1 = 0;
    uint32_t _free_payload : 1 = 0;

    static char *alloc_buffer(size_t bytes, bool prefer_psram)
    {
        if (bytes == 0) {
            return nullptr;
        }
        char *p = nullptr;
        if (prefer_psram) {
            p = static_cast<char *>(heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        }
        if (!p) {
            p = static_cast<char *>(heap_caps_malloc(bytes, MALLOC_CAP_8BIT));
        }
        return p;
    }

    void free_topic()
    {
        if (_free_topic && _topic) {
            heap_caps_free(_topic);
        }
        _topic = nullptr;
        _free_topic = 0U;
    }

    void free_payload()
    {
        if (_free_payload && _payload) {
            heap_caps_free(_payload);
        }
        _payload = nullptr;
        _payload_len = 0U;
        _free_payload = 0U;
    }
};

static_assert(std::is_trivially_copyable_v<HaspMessage>,
    "HaspMessage must remain trivially copyable for FreeRTOS queues");
static_assert(sizeof(HaspMessage) == 12, "Expected 12 bytes on 32-bit ESP32");