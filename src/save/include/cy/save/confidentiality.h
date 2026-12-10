// SPDX-License-Identifier: MIT
#pragma once
// Sealed save chunks: confidentiality for the scopes a project names. M11.e.
//
// `save-and-persistence` — "Integrity and confidentiality": "Where confidentiality is required,
// established authenticated encryption SHALL be used, applied after compression. Encryption SHALL
// NOT be described as integrity, and bespoke cryptography SHALL NOT be written."
//
// WHAT A SEALED CHUNK IS. The chunk's encoded bytes, compressed with Zstd, then sealed with
// AES-256-GCM through `cy::crypto` (Mbed TLS), behind a small header:
//
//   offset  size  field
//   0       4     magic "CYSC"
//   4       1     envelope version (1)
//   5       1     compression method (`assets::CompressionMethod`)
//   6       2     reserved, zero
//   8       4     uncompressed size, little-endian
//   12      12    nonce
//   24      n     ciphertext of the compressed bytes
//   24 + n  16    tag
//
// The tag covers the 24-byte header as associated data, so the size and the method cannot be
// altered either.
//
// INTEGRITY IS STILL THE CONTENT HASH. A sealed chunk is stored, named and verified exactly as a
// plain one is: under the BLAKE3 hash of the bytes in the store — here, the sealed bytes. A load
// checks that hash first, so an altered chunk is a `CorruptChunk` naming the chunk by hash, which
// is what the requirement asks for, and the tag is never what reports corruption. A tag that fails
// on a chunk whose hash matched means the key is not the one it was sealed with: `KeyRejected`.
//
// WHY THE NONCE IS DERIVED, NOT DRAWN. Chunks are content-addressed, so that an unchanged region
// costs nothing to save again and generations share storage. A random nonce would give every
// commit of an unchanged region new bytes and a new name, and confidentiality would cost the
// incremental save. The nonce is instead the first 96 bits of HMAC-SHA-256 of the compressed bytes
// under a key of its own, derived from the project key with HKDF beside the sealing key: the same
// chunk seals to the same bytes, and two different chunks share a nonce only if a 96-bit PRF output
// collides (about 2^-33 after 2^32 distinct chunks under one key). Sealing identical bytes
// identically reveals that two chunks are equal, which the store's names already reveal. This is
// the synthetic-IV construction of deterministic authenticated encryption, built from the
// primitives `cy::crypto` provides; no primitive is written here.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/crypto/crypto.h>
#include <cy/core/memory/array.h>
#include <cy/save/identity.h>

namespace cy::save {

/// The bit a scope occupies in `Confidentiality::scopes`.
[[nodiscard]] constexpr u32 scope_bit(Scope scope) noexcept {
    return 1U << static_cast<u32>(scope);
}

/// Which scopes are sealed, and the project key they are sealed under.
struct Confidentiality {
    /// The project key. Two derived keys come from it: one seals, one names nonces.
    crypto::SymmetricKey key;
    /// `scope_bit(...)` of every sealed scope. Zero seals nothing, which is the default.
    u32 scopes = 0;

    [[nodiscard]] bool covers(Scope scope) const noexcept {
        return (scopes & scope_bit(scope)) != 0;
    }
};

/// True when `stored` begins with the sealed-chunk magic. A plain chunk never does: it begins
/// with the serialisation layer's own chunk magic.
[[nodiscard]] bool is_sealed_chunk(Span<const u8> stored) noexcept;

/// Compress `plain` and seal it under `key` into `out`, replacing what `out` held.
[[nodiscard]] Status seal_chunk(const crypto::SymmetricKey& key, Span<const u8> plain,
                                Array<u8>& out) noexcept;

/// Open a sealed chunk into `out`: check its tag, then decompress.
///
/// Fails with PermissionDenied when the tag does not open — the wrong key, or no key at all
/// (`key` null) — and with Io when the envelope itself is malformed. A caller checks the chunk's
/// content hash BEFORE this, so that alteration is reported as corruption and not as a key problem.
[[nodiscard]] Status open_sealed_chunk(const crypto::SymmetricKey* key, Span<const u8> stored,
                                       Array<u8>& out) noexcept;

}  // namespace cy::save
