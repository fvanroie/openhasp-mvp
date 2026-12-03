
#pragma once

#include <cstddef>
#include <cstring>

class JsonBufferReader {
  public:
    JsonBufferReader(const char *data, size_t length) : data_(data), length_(length), position_(0)
    {}

    int read()
    {
        if (position_ >= length_)
            return -1;

        return static_cast<unsigned char>(data_[position_++]);
    }

    size_t readBytes(char *buffer, size_t length)
    {
        size_t remaining = length_ - position_;
        size_t count = length < remaining ? length : remaining;

        if (count == 0)
            return 0;

        memcpy(buffer, data_ + position_, count);
        position_ += count;

        return count;
    }

    size_t position() const
    {
        return position_;
    }

    size_t remaining() const
    {
        return length_ - position_;
    }

    size_t length() const
    {
        return length_;
    }

  private:
    const char *data_;
    size_t length_;
    size_t position_;
};
