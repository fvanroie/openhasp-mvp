#pragma once

#include "utils/HaspStreamReader.hpp"

#include "lvgl.h"
#include <cstddef>
#include <cstdint>

/**
 * @brief `HaspStreamReader` implementation over an open LVGL filesystem (`lv_fs`) file.
 *
 * Streams bytes directly from LVFS without buffering the entire file in RAM and
 * automatically closes the file handle on destruction or `close()`.
 */
class LvfsFileReader final : public HaspStreamReader {
  public:
    /** @brief Constructs a closed reader. */
    LvfsFileReader() = default;

    /**
     * @brief Opens `path` via `lv_fs_open()` for read access.
     * @param path LVFS file path (including drive letter prefix, e.g., `"L:/pages.jsonl"`).
     */
    explicit LvfsFileReader(const char *path)
    {
        open(path);
    }

    /** @brief Closes the underlying LVFS file handle if open. */
    ~LvfsFileReader() override
    {
        close();
    }

    LvfsFileReader(const LvfsFileReader &) = delete;
    LvfsFileReader &operator=(const LvfsFileReader &) = delete;

    /**
     * @brief Opens `path` for reading, closing any previously open handle first.
     * @param path LVFS file path to open.
     * @return `true` if opened successfully, `false` otherwise.
     */
    bool open(const char *path)
    {
        close();
        _position = 0;
        _open_res = LV_FS_RES_NOT_EX;

        reset_buffered_state();

        if (!path || !*path) {
            return false;
        }

        _open_res = lv_fs_open(&_file, path, LV_FS_MODE_RD);
        _is_open = (_open_res == LV_FS_RES_OK);
        return _is_open;
    }

    /** @brief Closes the LVFS file handle and marks the reader closed. */
    void close()
    {
        if (_is_open) {
            lv_fs_close(&_file);
            _is_open = false;
        }
        reset_buffered_state();
    }

    /**
     * @brief Indicates whether the file handle is open and ready for reading.
     * @return `true` if open, `false` otherwise.
     */
    bool is_open() const
    {
        return _is_open;
    }

    /**
     * @brief Returns the `lv_fs_res_t` code from the last `lv_fs_open()` attempt.
     * @return LVFS result status.
     */
    lv_fs_res_t open_status() const
    {
        return _open_res;
    }

  protected:
    int rawRead() override
    {
        if (!_is_open) {
            return -2;
        }
        uint8_t byte = 0;
        uint32_t bytes_read = 0;
        const lv_fs_res_t res = lv_fs_read(&_file, &byte, 1, &bytes_read);
        if (res != LV_FS_RES_OK || bytes_read == 0) {
            return -1;
        }
        _position += 1;
        return static_cast<int>(byte);
    }

    size_t rawReadBytes(char *buffer, size_t length) override
    {
        if (!_is_open || !buffer || length == 0) {
            return 0;
        }

        if (length > UINT32_MAX) {
            return 0;
        }

        uint32_t bytes_read = 0;
        const lv_fs_res_t res = lv_fs_read(&_file, buffer, static_cast<uint32_t>(length), &bytes_read);

        if (res != LV_FS_RES_OK) {
            return 0;
        }

        _position += bytes_read;
        return bytes_read;
    }

    bool rawSeekTo(size_t offset) override
    {
        if (!_is_open || offset > UINT32_MAX) {
            return false;
        }

        const lv_fs_res_t res = lv_fs_seek(&_file, static_cast<uint32_t>(offset), LV_FS_SEEK_SET);

        if (res != LV_FS_RES_OK) {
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
    lv_fs_file_t _file{};
    lv_fs_res_t _open_res = LV_FS_RES_NOT_EX;
    size_t _position = 0;
    bool _is_open = false;
};