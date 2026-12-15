// SPDX-License-Identifier: MIT
#ifndef CY_CORE_CRYPTO_CRYPTO_H
#define CY_CORE_CRYPTO_CRYPTO_H
// `core/crypto`: SHA-256, HMAC-SHA-256, HKDF-SHA-256, AES-256-GCM and a CSPRNG.
//
// `core-assets-and-io` — "Compression and cryptography": `core/crypto` SHALL provide SHA-256,
// BLAKE3, HMAC, AES-GCM and a CSPRNG, "backed by a vetted third-party implementation rather than
// hand-rolled primitives". BLAKE3 is the content hash in <cy/core/assets/hash.h>; this file is the
// rest of the list.
//
// NO PRIMITIVE IS WRITTEN HERE. Every function is a typed wrapper over Mbed TLS 3.6
// (deps/manifest.toml), built with the engine's own configuration (deps/mbedtls/
// cy_mbedtls_config.h) that compiles exactly these primitives. src/crypto.cpp is the only
// translation unit in the engine that includes an Mbed TLS header, so the library is replaceable
// by changing that file, which is the isolation `thirdparty-dependencies` requires.
//
// WHAT THE TYPES ARE FOR. A key is a `SymmetricKey`, never a byte pointer, so a function that
// wants one cannot be handed a hash or a nonce by accident. The AEAD's nonce and tag are fixed-size
// types for the same reason. `aead_open` writes nothing a caller may use unless it succeeds: the
// plaintext buffer is wiped when the tag does not verify.
//
// WHAT THE AEAD DOES NOT DO. It does not choose nonces. AES-GCM loses both confidentiality and
// authenticity when a nonce repeats under one key, so the CALLER owns uniqueness, and each caller
// documents how it keeps it: the package format derives a key per package with `hkdf_sha256` and
// names each sealed region's nonce by its offset (package_format.h); the save archive derives each
// chunk's nonce from an HMAC of the chunk under a key of its own (<cy/save/confidentiality.h>).

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>

namespace cy::crypto {

/// A SHA-256 or HMAC-SHA-256 digest.
struct Digest256 {
    static constexpr usize kByteLength = 32;
    u8 bytes[kByteLength] = {};

    /// Constant-time comparison: how long it takes does not depend on where two digests differ.
    friend bool operator==(const Digest256& a, const Digest256& b) noexcept;
    friend bool operator!=(const Digest256& a, const Digest256& b) noexcept { return !(a == b); }
};

/// A 256-bit symmetric key: an AES-256 key, or the input key material HKDF derives others from.
struct SymmetricKey {
    static constexpr usize kByteLength = 32;
    u8 bytes[kByteLength] = {};
};

/// The 96-bit nonce AES-GCM is specified for (NIST SP 800-38D, section 8.2).
struct AeadNonce {
    static constexpr usize kByteLength = 12;
    u8 bytes[kByteLength] = {};
};

/// The full 128-bit GCM authentication tag. Never truncated.
struct AeadTag {
    static constexpr usize kByteLength = 16;
    u8 bytes[kByteLength] = {};
};

/// SHA-256 (FIPS 180-4) of a whole buffer.
[[nodiscard]] Digest256 sha256(Span<const u8> message) noexcept;

/// HMAC-SHA-256 (RFC 2104) of `message` under `key`. Any key length is accepted.
[[nodiscard]] Digest256 hmac_sha256(Span<const u8> key, Span<const u8> message) noexcept;

/// HKDF-SHA-256 (RFC 5869): extract from `input_key` with `salt`, expand with `info` into `out`.
///
/// At most 255 * 32 bytes may be derived; more is refused with InvalidArgument.
[[nodiscard]] Status hkdf_sha256(Span<const u8> input_key, Span<const u8> salt, Span<const u8> info,
                                 Span<u8> out) noexcept;

/// A key derived with HKDF-SHA-256, for the common case of one key per purpose.
[[nodiscard]] Expected<SymmetricKey, Error> derive_key(const SymmetricKey& input_key,
                                                       Span<const u8> salt,
                                                       Span<const u8> info) noexcept;

/// AES-256-GCM: encrypt `plaintext` into `ciphertext` (the same length) and authenticate it
/// together with `associated`, writing the tag to `tag`.
///
/// `ciphertext` may alias `plaintext` exactly. The nonce MUST NOT repeat under one key; see the
/// note at the top of this file.
[[nodiscard]] Status aead_seal(const SymmetricKey& key, const AeadNonce& nonce,
                               Span<const u8> associated, Span<const u8> plaintext,
                               Span<u8> ciphertext, AeadTag& tag) noexcept;

/// AES-256-GCM: check `tag` over `ciphertext` and `associated`, and only then decrypt into
/// `plaintext` (the same length; it may alias `ciphertext` exactly).
///
/// A tag that does not verify — a wrong key, a wrong nonce, altered associated data, or an altered
/// ciphertext — fails with PermissionDenied and leaves `plaintext` zeroed. The four are
/// indistinguishable by design, so a caller that needs to say WHICH runs its own integrity check
/// (a content hash) first; this result is an authentication result, not a diagnosis.
[[nodiscard]] Status aead_open(const SymmetricKey& key, const AeadNonce& nonce,
                               Span<const u8> associated, Span<const u8> ciphertext,
                               const AeadTag& tag, Span<u8> plaintext) noexcept;

/// Fill `out` from the CSPRNG: a CTR_DRBG (NIST SP 800-90A) seeded from the operating system's
/// entropy source, one generator per thread so no call contends with another.
///
/// Fails with Unavailable when the operating system's source cannot be read, and never falls back
/// to anything weaker.
[[nodiscard]] Status random_bytes(Span<u8> out) noexcept;

/// A fresh random key from `random_bytes`.
[[nodiscard]] Expected<SymmetricKey, Error> random_key() noexcept;

/// Overwrite `bytes` with zeros in a way the optimiser may not remove.
void wipe(Span<u8> bytes) noexcept;

}  // namespace cy::crypto

#endif  // CY_CORE_CRYPTO_CRYPTO_H
