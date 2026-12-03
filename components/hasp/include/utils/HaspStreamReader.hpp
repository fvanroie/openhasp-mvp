#pragma once

#include <cstddef>
#include <cstdint>

/**
 * @brief Non-owning byte-stream interface for JSONL deserialization and error snippets.
 *
 * Provides sequential byte reading (`read()` and `readBytes()`), cursor inspection
 * (`position()`), and random rewinding (`seek_to()`) so memory buffers and LVFS
 * files can be parsed and diagnosed through a single loop.
 */
class HaspStreamReader {
  public:
    virtual ~HaspStreamReader() = default;

    /**
     * @brief Reads and consumes a single byte from the stream.
     * @return Byte value (`0` to `255`), or `-1` on EOF or read error.
     */
    virtual int read() = 0;

    /**
     * @brief Reads up to `length` bytes into `buffer` and advances the cursor.
     * @param buffer Destination buffer receiving stream bytes.
     * @param length Maximum number of bytes to read.
     * @return Number of bytes read (`0` on EOF or error).
     */
    virtual size_t readBytes(char *buffer, size_t length) = 0;

    /**
     * @brief Seeks to an absolute byte offset from the start of the stream.
     * @param offset Zero-based byte offset.
     * @return `true` if seek succeeded, `false` otherwise.
     */
    virtual bool seek_to(size_t offset) = 0;

    /**
     * @brief Returns the current zero-based byte offset in the stream.
     * @return Current read position in bytes.
     */
    virtual size_t position() const = 0;
};