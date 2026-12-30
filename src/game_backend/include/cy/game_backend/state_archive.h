// SPDX-License-Identifier: MIT
// cy/game_backend/state_archive.h — values to bytes and back, by one description of them. Openspec
// change `menu-and-saves`, ABI 1.28's `play_state_save` and `play_state_restore`.
//
// Whoever has a state says once what it is made of, in a `keep(archive)`, and the archive either
// writes that down or reads it back into the same members. So the two cannot come to disagree, and
// a member that is forgotten is forgotten in both, which a comparison of a match that went on with
// one that was restored finds.
//
// Every value is written by itself, in as many bytes as its type has and the least significant
// first, which is how every machine the engine runs on holds it: no struct's padding or layout is
// in the bytes. There is no tag either. The version before them says which description they are of
// (`play_state.h`), and another version is refused.
//
// Reading never goes past the end and never allocates more than the bytes that are left could
// fill. What does not fit makes `ok()` false for good.

#pragma once

#include <cy/core/base/types.h>
#include <cy/core/math/shapes.h>
#include <cy/core/math/transform.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/array.h>
#include <cy/core/values/name.h>

#include <cstring>
#include <string_view>
#include <type_traits>

namespace cy::game_backend {

/// Values as bytes, written or read by the same calls: what a service has to say of its state is
/// one `keep(archive)` for both ways.
class StateArchive {
public:
    /// One that writes, after what `out` holds already.
    explicit StateArchive(Array<u8>& out) noexcept : out_(&out) {}
    /// One that reads.
    explicit StateArchive(Span<const u8> in) noexcept : in_(in) {}

    [[nodiscard]] bool reading() const noexcept { return out_ == nullptr; }
    /// Whether everything so far was written, or was there to be read.
    [[nodiscard]] bool ok() const noexcept { return ok_; }
    /// Whether nothing is left to be read.
    [[nodiscard]] bool spent() const noexcept { return at_ == in_.size(); }
    /// What was read cannot be.
    void refuse() noexcept { ok_ = false; }

    /// Each of `values`, one after the other.
    template <class... T>
    void operator()(T&... values) noexcept {
        (value(values), ...);
    }

    /// As many of `items` as there are, each by `each(item)`. A new one is `make()`.
    template <class T, class Make, class Each>
    void list(Array<T>& items, const Make& make, const Each& each) noexcept {
        u32 count = static_cast<u32>(items.size());
        value(count);
        if (!reading()) {
            for (T& item : items.span()) {
                each(item);
            }
            return;
        }
        items.clear();
        // Nothing takes less than a byte.
        if (count > in_.size() - at_) {
            refuse();
        }
        for (u32 index = 0; index < count && ok_; ++index) {
            if (!items.push_back(make())) {
                refuse();
                return;
            }
            each(items[items.size() - 1U]);
        }
    }

    /// Numbers, or vectors of them, all at once.
    template <class T>
    void bulk(Array<T>& items) noexcept {
        static_assert(std::is_arithmetic_v<T> || std::is_same_v<T, Vec2> ||
                      std::is_same_v<T, Vec3>);
        u32 count = static_cast<u32>(items.size());
        value(count);
        if (reading()) {
            const bool fits = ok_ && count <= (in_.size() - at_) / sizeof(T);
            if (!fits || !items.resize(count)) {
                refuse();
                return;
            }
        }
        raw(items.data(), usize{count} * sizeof(T));
    }

private:
    template <class T>
        requires(std::is_arithmetic_v<T> || std::is_enum_v<T>)
    void value(T& number) noexcept {
        if constexpr (std::is_same_v<T, bool>) {
            u8 byte = number ? 1U : 0U;
            raw(&byte, 1);
            number = byte != 0U;
        } else {
            raw(&number, sizeof(T));
        }
    }
    void value(Vec2& v) noexcept { (*this)(v.x, v.y); }
    void value(Vec3& v) noexcept { (*this)(v.x, v.y, v.z); }
    void value(Quat& q) noexcept { (*this)(q.x, q.y, q.z, q.w); }
    void value(Aabb& box) noexcept { (*this)(box.min, box.max); }
    void value(Transform& at) noexcept { (*this)(at.translation, at.rotation, at.scale); }
    void value(Name& name) noexcept {
        const std::string_view text = reading() ? std::string_view() : name.text();
        u32 length = static_cast<u32>(text.size());
        value(length);
        if (!reading()) {
            write(text.data(), length);
        } else if (length <= in_.size() - at_) {
            name = Name::intern(
                std::string_view(reinterpret_cast<const char*>(in_.data() + at_), length));
            at_ += length;
        } else {
            refuse();
        }
    }

    void raw(void* bytes, usize size) noexcept {
        if (!reading()) {
            write(bytes, size);
            return;
        }
        if (!ok_ || size > in_.size() - at_) {
            refuse();
            return;
        }
        if (size != 0U) {
            std::memcpy(bytes, in_.data() + at_, size);
        }
        at_ += size;
    }
    void write(const void* bytes, usize size) noexcept {
        ok_ = ok_ && out_->append(Span<const u8>(static_cast<const u8*>(bytes), size)).has_value();
    }

    Array<u8>* out_ = nullptr;
    Span<const u8> in_;
    usize at_ = 0;
    bool ok_ = true;
};

}  // namespace cy::game_backend
