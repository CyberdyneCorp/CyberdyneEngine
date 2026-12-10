// SPDX-License-Identifier: MIT
// `core/crypto` over the pinned Mbed TLS. The only translation unit in the engine that includes an
// Mbed TLS header; see crypto.h.

#include <cy/core/crypto/crypto.h>

#include <mbedtls/constant_time.h>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/gcm.h>
#include <mbedtls/hkdf.h>
#include <mbedtls/md.h>
#include <mbedtls/platform_util.h>
#include <mbedtls/sha256.h>

#include <algorithm>

namespace cy::crypto {
namespace {

constexpr unsigned kAesKeyBits = SymmetricKey::kByteLength * 8;

/// The largest output HKDF-SHA-256 can produce (RFC 5869, section 2.3).
constexpr usize kHkdfMaxOutput = usize{255} * Digest256::kByteLength;

/// Personalisation for every thread's generator, so its first output is domain-separated from any
/// other CTR_DRBG seeded from the same source.
constexpr unsigned char kPersonalisation[] = "cy::crypto::random_bytes";

const mbedtls_md_info_t* sha256_info() noexcept {
    return mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
}

/// One GCM context for the length of one call, freed on every path.
class GcmContext {
public:
    explicit GcmContext(const SymmetricKey& key) noexcept {
        mbedtls_gcm_init(&context_);
        keyed_ = mbedtls_gcm_setkey(&context_, MBEDTLS_CIPHER_ID_AES, key.bytes, kAesKeyBits) == 0;
    }
    ~GcmContext() { mbedtls_gcm_free(&context_); }

    GcmContext(const GcmContext&) = delete;
    GcmContext& operator=(const GcmContext&) = delete;

    [[nodiscard]] bool keyed() const noexcept { return keyed_; }
    [[nodiscard]] mbedtls_gcm_context* get() noexcept { return &context_; }

private:
    mbedtls_gcm_context context_{};
    bool keyed_ = false;
};

/// A thread's CSPRNG: the operating system's entropy feeding a CTR_DRBG. Seeded on first use and
/// freed when the thread ends; Mbed TLS reseeds it from the same source on its own schedule.
class ThreadGenerator {
public:
    ThreadGenerator() noexcept {
        mbedtls_entropy_init(&entropy_);
        mbedtls_ctr_drbg_init(&generator_);
        seeded_ = mbedtls_ctr_drbg_seed(&generator_, mbedtls_entropy_func, &entropy_,
                                        kPersonalisation, sizeof(kPersonalisation) - 1) == 0;
    }
    ~ThreadGenerator() {
        mbedtls_ctr_drbg_free(&generator_);
        mbedtls_entropy_free(&entropy_);
    }

    ThreadGenerator(const ThreadGenerator&) = delete;
    ThreadGenerator& operator=(const ThreadGenerator&) = delete;

    [[nodiscard]] Status fill(Span<u8> out) noexcept {
        if (!seeded_) {
            return fail(ErrorCode::Unavailable,
                        "the random generator could not be seeded from the operating system");
        }
        usize done = 0;
        while (done < out.size()) {
            const usize step = std::min<usize>(out.size() - done, MBEDTLS_CTR_DRBG_MAX_REQUEST);
            if (mbedtls_ctr_drbg_random(&generator_, out.data() + done, step) != 0) {
                wipe(out);
                return fail(ErrorCode::Unavailable,
                            "the random generator failed to reseed from the operating system");
            }
            done += step;
        }
        return ok();
    }

private:
    mbedtls_entropy_context entropy_{};
    mbedtls_ctr_drbg_context generator_{};
    bool seeded_ = false;
};

}  // namespace

bool operator==(const Digest256& a, const Digest256& b) noexcept {
    return mbedtls_ct_memcmp(a.bytes, b.bytes, Digest256::kByteLength) == 0;
}

Digest256 sha256(Span<const u8> message) noexcept {
    Digest256 digest;
    // Cannot fail for a SHA-256 (as against SHA-224) request over a buffer that exists.
    (void)mbedtls_sha256(message.data(), message.size(), digest.bytes, 0);
    return digest;
}

Digest256 hmac_sha256(Span<const u8> key, Span<const u8> message) noexcept {
    Digest256 digest;
    // Fails only for an unknown digest or an allocation failure inside the MD layer; the first is
    // impossible here, and the second leaves `digest` zeroed, which no comparison accepts.
    (void)mbedtls_md_hmac(sha256_info(), key.data(), key.size(), message.data(), message.size(),
                          digest.bytes);
    return digest;
}

Status hkdf_sha256(Span<const u8> input_key, Span<const u8> salt, Span<const u8> info,
                   Span<u8> out) noexcept {
    if (out.size() > kHkdfMaxOutput) {
        return fail(ErrorCode::InvalidArgument, "HKDF-SHA-256 derives at most 8160 bytes");
    }
    if (mbedtls_hkdf(sha256_info(), salt.data(), salt.size(), input_key.data(), input_key.size(),
                     info.data(), info.size(), out.data(), out.size()) != 0) {
        wipe(out);
        return fail(ErrorCode::Internal, "HKDF-SHA-256 failed");
    }
    return ok();
}

Expected<SymmetricKey, Error> derive_key(const SymmetricKey& input_key, Span<const u8> salt,
                                         Span<const u8> info) noexcept {
    SymmetricKey key;
    if (Status derived =
            hkdf_sha256(Span<const u8>(input_key.bytes), salt, info, Span<u8>(key.bytes));
        !derived) {
        return make_unexpected(derived.error());
    }
    return key;
}

Status aead_seal(const SymmetricKey& key, const AeadNonce& nonce, Span<const u8> associated,
                 Span<const u8> plaintext, Span<u8> ciphertext, AeadTag& tag) noexcept {
    if (ciphertext.size() != plaintext.size()) {
        return fail(ErrorCode::InvalidArgument, "the ciphertext buffer must match the plaintext");
    }
    GcmContext context(key);
    if (!context.keyed()) {
        return fail(ErrorCode::Internal, "the AES-256 key schedule could not be set up");
    }
    if (mbedtls_gcm_crypt_and_tag(context.get(), MBEDTLS_GCM_ENCRYPT, plaintext.size(), nonce.bytes,
                                  AeadNonce::kByteLength, associated.data(), associated.size(),
                                  plaintext.data(), ciphertext.data(), AeadTag::kByteLength,
                                  tag.bytes) != 0) {
        wipe(ciphertext);
        return fail(ErrorCode::Internal, "AES-256-GCM sealing failed");
    }
    return ok();
}

Status aead_open(const SymmetricKey& key, const AeadNonce& nonce, Span<const u8> associated,
                 Span<const u8> ciphertext, const AeadTag& tag, Span<u8> plaintext) noexcept {
    if (ciphertext.size() != plaintext.size()) {
        return fail(ErrorCode::InvalidArgument, "the plaintext buffer must match the ciphertext");
    }
    GcmContext context(key);
    if (!context.keyed()) {
        return fail(ErrorCode::Internal, "the AES-256 key schedule could not be set up");
    }
    // Mbed TLS checks the tag in constant time and zeroes the output when it does not match.
    if (mbedtls_gcm_auth_decrypt(context.get(), ciphertext.size(), nonce.bytes,
                                 AeadNonce::kByteLength, associated.data(), associated.size(),
                                 tag.bytes, AeadTag::kByteLength, ciphertext.data(),
                                 plaintext.data()) != 0) {
        wipe(plaintext);
        return fail(ErrorCode::PermissionDenied,
                    "the authentication tag does not match: wrong key, or altered bytes");
    }
    return ok();
}

Status random_bytes(Span<u8> out) noexcept {
    thread_local ThreadGenerator generator;
    return generator.fill(out);
}

Expected<SymmetricKey, Error> random_key() noexcept {
    SymmetricKey key;
    if (Status filled = random_bytes(Span<u8>(key.bytes)); !filled) {
        return make_unexpected(filled.error());
    }
    return key;
}

void wipe(Span<u8> bytes) noexcept {
    if (!bytes.empty()) {
        mbedtls_platform_zeroize(bytes.data(), bytes.size());
    }
}

}  // namespace cy::crypto
