#pragma once
// SPDX-License-Identifier: MIT
// Fixed little-endian records written and read front to back, for a payload whose shape is its
// version's.
//
// `ByteReader` answers every read with an `Expected`. A payload of a dozen numbers wants one check:
// these remember the first failure, so a decoder reads every field and asks once, before it uses a
// count or an index it read.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>
#include <cy/core/serialize/wire.h>

#include <bit>
#include <string_view>

namespace cy::serialize {

class RecordWriter {
public:
    explicit RecordWriter(Array<u8>& out) noexcept : bytes_(out) {}

    RecordWriter& put_u8(u8 value) noexcept { return keep(bytes_.write_u8(value)); }
    RecordWriter& put_u16(u16 value) noexcept { return keep(bytes_.write_u16(value)); }
    RecordWriter& put_u32(u32 value) noexcept { return keep(bytes_.write_u32(value)); }
    RecordWriter& put_u64(u64 value) noexcept { return keep(bytes_.write_u64(value)); }
    RecordWriter& put_f32(f32 value) noexcept { return put_u32(std::bit_cast<u32>(value)); }
    /// A 32-bit length, then the bytes.
    RecordWriter& put_text(std::string_view text) noexcept {
        put_u32(static_cast<u32>(text.size()));
        return keep(bytes_.write_bytes(text.data(), text.size()));
    }

    /// The first write that failed, or success.
    [[nodiscard]] Status status() const noexcept { return status_; }

private:
    RecordWriter& keep(const Status& written) noexcept {
        if (status_ && !written) {
            status_ = written;
        }
        return *this;
    }

    ByteWriter bytes_;
    Status status_ = ok();
};

class RecordReader {
public:
    explicit RecordReader(Span<const u8> bytes) noexcept : bytes_(bytes.data(), bytes.size()) {}

    /// Zero once a read has run past the end, and from then on.
    [[nodiscard]] u8 take_u8() noexcept { return take(bytes_.read_u8()); }
    [[nodiscard]] u16 take_u16() noexcept { return take(bytes_.read_u16()); }
    [[nodiscard]] u32 take_u32() noexcept { return take(bytes_.read_u32()); }
    [[nodiscard]] u64 take_u64() noexcept { return take(bytes_.read_u64()); }
    [[nodiscard]] f32 take_f32() noexcept { return std::bit_cast<f32>(take_u32()); }
    /// Views the payload. Empty when it does not hold the length it states.
    [[nodiscard]] std::string_view take_text() noexcept {
        const Expected<Span<const u8>, Error> text = bytes_.read_bytes(take_u32());
        failed_ = failed_ || !text;
        return failed_
                   ? std::string_view{}
                   : std::string_view{reinterpret_cast<const char*>(text->data()), text->size()};
    }

    [[nodiscard]] bool failed() const noexcept { return failed_; }
    /// Whether `count` records of `size` bytes can still follow: ask before allocating for them.
    [[nodiscard]] bool holds(u64 count, u64 size) const noexcept {
        return !failed_ && count <= bytes_.remaining() / size;
    }
    /// Whether every read succeeded and nothing follows the last.
    [[nodiscard]] bool complete() const noexcept { return !failed_ && bytes_.empty(); }

private:
    template <typename T>
    [[nodiscard]] T take(Expected<T, Error> read) noexcept {
        failed_ = failed_ || !read;
        return failed_ ? T{} : read.value();
    }

    ByteReader bytes_;
    bool failed_ = false;
};

}  // namespace cy::serialize
