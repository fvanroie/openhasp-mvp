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
     * @brief Assigns an existing topic buffer pointer, optionally transferring ownership.
     * @param ptr Topic buffer pointer.
     * @param owned `true` if `release()` should free `ptr` with `heap_caps_free`.
     */
    void set_topic_ptr(char *ptr, bool owned = true)
    {
        free_topic();
        _topic = ptr;
        _free_topic = (ptr != nullptr && owned) ? 1U : 0U;
    }

    /**
     * @brief Attaches a non-owned binary payload buffer without freeing it.
     * @param bytes Pointer to payload bytes.
     * @param size Payload length in bytes (must not exceed `kMaxPayloadBytes`).
     * @return `true` if set, `false` if `size` exceeds `kMaxPayloadBytes`.
     */
    bool static_msg_bin(const void *bytes, size_t size)
    {
        free_payload();
        if (size > kMaxPayloadBytes) {
            return false;
        }
        _payload = static_cast<char *>(const_cast<void *>(bytes));
        _payload_len = static_cast<uint32_t>(size);
        _free_payload = 0U;
        return true;
    }

    /**
     * @brief Attaches a non-owned null-terminated text payload without freeing it.
     * @param str Null-terminated text string (must not exceed `kMaxPayloadBytes`).
     * @return `true` if set, `false` if length exceeds `kMaxPayloadBytes`.
     */
    bool static_msg_txt(const char *str)
    {
        return static_msg_bin(str, str ? std::strlen(str) : 0);
    }

    /**
     * @brief Allocates and copies a binary payload, preferring PSRAM and appending `'\0'`.
     * @param bytes Source bytes to copy.
     * @param size Number of payload bytes (must not exceed `kMaxPayloadBytes`).
     * @param prefer_psram `true` to try PSRAM (`MALLOC_CAP_SPIRAM`) before internal RAM.
     * @return `true` on success, `false` on invalid arguments, oversized payload, or OOM.
     */
    bool copy_msg_bin(const void *bytes, size_t size, bool prefer_psram = true)
    {
        free_payload();
        if (size > kMaxPayloadBytes || (!bytes && size > 0)) {
            return false;
        }
        // Reserve 1 byte for '\0' for text/JSONL consumers while storing raw `size`.
        char *buf = alloc_buffer(size + 1, prefer_psram);
        if (!buf) {
            return false;
        }
        if (size > 0) {
            std::memcpy(buf, bytes, size);
        }
        buf[size] = '\0';
        _payload = buf;
        _payload_len = static_cast<uint32_t>(size);
        _free_payload = 1U;
        return true;
    }

    /**
     * @brief Allocates and copies a null-terminated text payload, preferring PSRAM.
     * @param str Null-terminated text string (length must not exceed `kMaxPayloadBytes`).
     * @param prefer_psram `true` to try PSRAM (`MALLOC_CAP_SPIRAM`) before internal RAM.
     * @return `true` on success, `false` if `str` is null, too large, or OOM.
     */
    bool copy_msg_txt(const char *str, bool prefer_psram = true)
    {
        if (!str) {
            free_payload();
            return false;
        }
        return copy_msg_bin(str, std::strlen(str), prefer_psram);
    }

    /**
     * @brief Assigns an existing payload buffer pointer, optionally transferring ownership.
     * @param ptr Payload buffer pointer.
     * @param size Payload byte length (must not exceed `kMaxPayloadBytes`).
     * @param owned `true` if `release()` should free `ptr` with `heap_caps_free`.
     * @return `true` on success, `false` if `size` exceeds `kMaxPayloadBytes`.
     */
    bool set_msg_ptr(char *ptr, size_t size, bool owned = true)
    {
        free_payload();
        if (size > kMaxPayloadBytes) {
            if (ptr && owned) {
                heap_caps_free(ptr);
            }
            return false;
        }
        _payload = ptr;
        _payload_len = ptr ? static_cast<uint32_t>(size) : 0U;
        _free_payload = (ptr != nullptr && owned) ? 1U : 0U;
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
     * @brief Frees any owned topic/payload buffers and resets message fields.
     */
    void release()
    {
        free_topic();
        free_payload();
        _source = 0U;
    }

    /**
     * @brief Clears internal buffer pointers and lengths without freeing memory.
     *
     * Use after transferring ownership of a trivially copied envelope into a FreeRTOS queue.
     */
    void detach()
    {
        _topic = nullptr;
        _payload = nullptr;
        _payload_len = 0U;
        _source = 0U;
    }

  private:
    char *_topic = nullptr;
    char *_payload = nullptr;
    uint32_t _payload_len : 20;
    uint32_t _reserved : 6;
    uint32_t _source : 4;
    uint32_t _free_topic : 1;
    uint32_t _free_payload : 1;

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