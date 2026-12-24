#pragma once

#include "utils/HaspMessage.hpp"
#include "utils/HaspStreamReader.hpp"

#include <cstddef>
#include <cstring>

/**
 * @brief `HaspStreamReader` implementation over a non-owned in-memory buffer or `HaspMessage`.
 */
class HaspMessageReader final : public HaspStreamReader {
  public:
    /** @brief Constructs an empty reader pointing to `nullptr` at offset `0`. */
    HaspMessageReader() = default;

    /**
     * @brief Constructs a reader over a non-owned byte span.
     * @param data Pointer to payload bytes (may be `nullptr` if `length` is `0`).
     * @param length Number of valid bytes in `data`.
     */
    HaspMessageReader(const char *data, size_t length)
        : _data((data && length > 0) ? data : nullptr), _length((data && length > 0) ? length : 0), _position(0)
    {}

    /**
     * @brief Constructs a reader over an existing `HaspMessage`.
     * @param msg Source message whose payload span is read sequentially.
     */
    explicit HaspMessageReader(const HaspMessage &msg) : HaspMessageReader(msg.get_msg(), msg.get_msg_size())
    {}

    /**
     * @brief Attaches a new `HaspMessage` payload and resets cursor position to `0`.
     * @param msg Source message to read from.
     */
    void attach(const HaspMessage &msg)
    {
        attach(msg.get_msg(), msg.get_msg_size());
    }

    /**
     * @brief Attaches a raw byte span and resets cursor position to `0`.
     * @param data Pointer to payload bytes.
     * @param length Number of valid bytes in `data`.
     */
    void attach(const char *data, size_t length)
    {
        _data = (data && length > 0) ? data : nullptr;
        _length = (data && length > 0) ? length : 0;
        _position = 0;

        reset_buffered_state();
    }

    /** @brief Resets the read cursor back to byte `0`. */
    void reset()
    {
        _position = 0;
        reset_buffered_state();
    }

    /** @brief Returns remaining unread bytes from `position()` to `length()`. */
    size_t remaining() const
    {
        return (_position < _length) ? (_length - _position) : 0;
    }

    /** @brief Returns total buffer length in bytes. */
    size_t length() const
    {
        return _length;
    }

    /** @brief Returns the number of unread bytes. */
    size_t available() const
    {
        return remaining();
    }

  protected:
    int rawRead() override
    {
        if (!_data || _position >= _length) {
            return -1;
        }
        return static_cast<unsigned char>(_data[_position++]);
    }

    size_t rawReadBytes(char *buffer, size_t length) override
    {
        if (!_data || !buffer || length == 0 || _position >= _length) {
            return 0;
        }
        const size_t avail = _length - _position;
        const size_t count = (length < avail) ? length : avail;
        std::memcpy(buffer, _data + _position, count);
        _position += count;
        return count;
    }

    bool rawSeekTo(size_t offset) override
    {
        if (offset > _length) {
            return false;
        }
        if (!_data && offset > 0) {
            return false;
        }
        _position = offset;
        return true;
    }

    size_t rawPosition() const override
    {
        return _position;
    }

  private:
    const char *_data = nullptr;
    size_t _length = 0;
    size_t _position = 0;
};