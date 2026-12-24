
#pragma once

#include <cstddef>
#include <cstdint>

/**
 * @brief Buffered byte-stream interface for JSON deserialization.
 *
 * Provides sequential reading, one-byte lookahead, cursor inspection
 * and seeking.
 *
 * Derived classes implement only the underlying raw operations.
 */
class HaspStreamReader {
  public:
    virtual ~HaspStreamReader() = default;

    HaspStreamReader() = default;

    HaspStreamReader(const HaspStreamReader &) = delete;
    HaspStreamReader &operator=(const HaspStreamReader &) = delete;

    /**
     * @brief Reads and consumes a single byte.
     * @return Byte value (0–255), or -1 on EOF/error.
     */
    int read()
    {
        if (_peek_valid) {
            _peek_valid = false;
            return _peek_byte;
        }

        return rawRead();
    }

    /**
     * @brief Reads the next byte without consuming it.
     * @return Byte value (0–255), or -1 on EOF/error.
     */
    int peek()
    {
        if (!_peek_valid) {
            _peek_byte = rawRead();

            if (_peek_byte < 0) {
                return -1;
            }

            _peek_valid = true;
        }

        return _peek_byte;
    }

    /**
     * @brief Indicates whether another byte can be read.
     *
     * Uses peek(), so the byte is buffered but not consumed.
     *
     * @return True if a byte is available, false on EOF or error.
     */
    bool has_data()
    {
        return peek() >= 0;
    }

    /**
     * @brief Reads up to length bytes into buffer.
     * @return Number of bytes read.
     */
    size_t readBytes(char *buffer, size_t length)
    {
        if (!buffer || length == 0) {
            return 0;
        }

        size_t count = 0;

        // Consume pending peeked byte first.
        if (_peek_valid) {
            buffer[count++] = static_cast<char>(_peek_byte);
            _peek_valid = false;
        }

        if (count < length) {
            count += rawReadBytes(buffer + count, length - count);
        }

        return count;
    }

    /**
     * @brief Discards the next count bytes.
     * @param count Number of bytes to consume.
     * @return True if all bytes were consumed, false on EOF or read error.
     */
    bool skip(size_t count)
    {
        char discard[32];

        while (count > 0) {
            const size_t n = count < sizeof(discard) ? count : sizeof(discard);

            const size_t skipped = readBytes(discard, n);

            if (skipped != n) {
                return false;
            }

            count -= skipped;
        }

        return true;
    }

    /**
     * @brief Seeks to an absolute byte offset.
     */
    bool seek_to(size_t offset)
    {
        if (!rawSeekTo(offset)) {
            return false;
        }

        _peek_valid = false;
        _peek_byte = -1;

        return true;
    }

    /**
     * @brief Returns the logical read position.
     *
     * A pending peek does not count as consumed.
     */
    size_t position() const
    {
        const size_t pos = rawPosition();

        return (_peek_valid && pos > 0) ? pos - 1 : pos;
    }

  protected:
    /** @brief Reads one byte from the underlying source. */
    virtual int rawRead() = 0;

    /** @brief Reads multiple bytes from the underlying source. */
    virtual size_t rawReadBytes(char *buffer, size_t length) = 0;

    /** @brief Seeks the underlying source. */
    virtual bool rawSeekTo(size_t offset) = 0;

    /** @brief Returns the underlying source position. */
    virtual size_t rawPosition() const = 0;

    void reset_buffered_state()
    {
        _peek_byte = -1;
        _peek_valid = false;
    }

  private:
    int _peek_byte = -1;
    bool _peek_valid = false;
};
