#pragma once
// SPDX-License-Identifier: MIT
// Storing a backend resource record whose description names its own copy of the resource's name.
//
// Every backend keeps a record per resource that holds the caller's description and a fixed-size
// copy of its name, and points the stored description's `name` at that copy, so that
// `texture_description()` and `buffer_description()` hand out a name that lives as long as the
// resource. The record is built on the stack and copied (or moved) into a HandlePool slot, and the
// copy carries the pointer along unchanged: the stored description would name the dead stack
// record. AddressSanitizer reports it as a stack-use-after-return the first time anything reads the
// name, and without a sanitizer the name silently reads whatever the next create call wrote there.
//
// So the pointer is set on the copy that lives in the pool, after it is stored, and only there.

#include <utility>

namespace cy::rhi {

/// Stores `record` in `pool` and points the stored copy's `desc.name` at the stored copy's own
/// `name.text`. `Record` is any backend record with a `desc` whose `name` is a `const char*` and a
/// `name` whose `text` is a character array; `Pool` is a HandlePool of them.
template <class Pool, class Record>
[[nodiscard]] auto create_named_record(Pool& pool, Record&& record) noexcept {
    auto handle = pool.create(std::forward<Record>(record));
    if (!handle) {
        return handle;
    }
    // A handle the pool just issued always resolves; the test is for the compiler's benefit.
    if (auto* stored = pool.resolve(*handle); stored != nullptr) {
        stored->desc.name = stored->name.text;
    }
    return handle;
}

}  // namespace cy::rhi
