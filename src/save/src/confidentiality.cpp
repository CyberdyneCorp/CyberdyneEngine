// SPDX-License-Identifier: MIT
// Sealed save chunks over `cy::crypto`. The envelope and the reasoning are in confidentiality.h.

#include <cy/save/confidentiality.h>

#include <cy/core/assets/compression.h>

#include <cstring>

namespace cy::save {
namespace {

constexpr u8 kMagic[4] = {'C', 'Y', 'S', 'C'};
constexpr u8 kEnvelopeVersion = 1;
constexpr usize kHeaderBytes = 24;
constexpr usize kNonceOffset = 12;
constexpr usize kTagBytes = crypto::AeadTag::kByteLength;
constexpr assets::CompressionMethod kMethod = assets::CompressionMethod::Zstd;

constexpr u8 kSealingPurpose[] = "cy.save.chunk.seal.v1";
constexpr u8 kNoncePurpose[] = "cy.save.chunk.nonce.v1";

void write_u32(u8* out, u32 value) noexcept {
    for (usize i = 0; i < 4; ++i) {
        out[i] = static_cast<u8>(value >> (i * 8));
    }
}

u32 read_u32(const u8* in) noexcept {
    u32 value = 0;
    for (usize i = 0; i < 4; ++i) {
        value |= static_cast<u32>(in[i]) << (i * 8);
    }
    return value;
}

/// The two keys the project key stands for: one seals, one names nonces. Separate, so a nonce is
/// never computed under the key it is then used with.
struct ChunkKeys {
    crypto::SymmetricKey sealing;
    crypto::SymmetricKey naming;
};

Expected<ChunkKeys, Error> derive_keys(const crypto::SymmetricKey& project_key) noexcept {
    ChunkKeys keys;
    Expected<crypto::SymmetricKey, Error> sealing = crypto::derive_key(
        project_key, {}, Span<const u8>(kSealingPurpose, sizeof(kSealingPurpose) - 1));
    if (!sealing) {
        return make_unexpected(sealing.error());
    }
    Expected<crypto::SymmetricKey, Error> naming = crypto::derive_key(
        project_key, {}, Span<const u8>(kNoncePurpose, sizeof(kNoncePurpose) - 1));
    if (!naming) {
        return make_unexpected(naming.error());
    }
    keys.sealing = sealing.value();
    keys.naming = naming.value();
    return keys;
}

}  // namespace

bool is_sealed_chunk(Span<const u8> stored) noexcept {
    return stored.size() >= sizeof(kMagic) &&
           std::memcmp(stored.data(), kMagic, sizeof(kMagic)) == 0;
}

Status seal_chunk(const crypto::SymmetricKey& key, Span<const u8> plain, Array<u8>& out) noexcept {
    if (plain.size() > 0xFFFF'FFFFU) {
        return fail(ErrorCode::InvalidArgument, "a save chunk is limited to 4 GiB");
    }
    Expected<ChunkKeys, Error> keys = derive_keys(key);
    if (!keys) {
        return make_unexpected(keys.error());
    }

    // Compression first: ciphertext does not compress, so the order is the requirement's.
    const usize bound = assets::compress_bound(kMethod, plain.size());
    if (Status grown = out.resize(kHeaderBytes + bound + kTagBytes); !grown) {
        return grown;
    }
    Expected<usize, Error> compressed =
        assets::compress(kMethod, assets::CompressionLevel::Balanced, plain.data(), plain.size(),
                         out.data() + kHeaderBytes, bound);
    if (!compressed) {
        return make_unexpected(compressed.error());
    }
    const Span<u8> body(out.data() + kHeaderBytes, compressed.value());

    u8* header = out.data();
    std::memcpy(header, kMagic, sizeof(kMagic));
    header[4] = kEnvelopeVersion;
    header[5] = static_cast<u8>(kMethod);
    header[6] = 0;
    header[7] = 0;
    write_u32(header + 8, static_cast<u32>(plain.size()));
    const crypto::Digest256 name =
        crypto::hmac_sha256(Span<const u8>(keys.value().naming.bytes), body);
    std::memcpy(header + kNonceOffset, name.bytes, crypto::AeadNonce::kByteLength);

    crypto::AeadNonce nonce;
    std::memcpy(nonce.bytes, header + kNonceOffset, crypto::AeadNonce::kByteLength);
    crypto::AeadTag tag;
    if (Status sealed = crypto::aead_seal(keys.value().sealing, nonce,
                                          Span<const u8>(header, kHeaderBytes), body, body, tag);
        !sealed) {
        return sealed;
    }
    std::memcpy(out.data() + kHeaderBytes + body.size(), tag.bytes, kTagBytes);
    return out.resize(kHeaderBytes + body.size() + kTagBytes);
}

Status open_sealed_chunk(const crypto::SymmetricKey* key, Span<const u8> stored,
                         Array<u8>& out) noexcept {
    if (!is_sealed_chunk(stored) || stored.size() < kHeaderBytes + kTagBytes) {
        return fail(ErrorCode::Io, "the sealed chunk is shorter than its envelope");
    }
    const u8* header = stored.data();
    if (header[4] != kEnvelopeVersion || header[5] != static_cast<u8>(kMethod)) {
        return fail(ErrorCode::Io, "the sealed chunk's envelope is not one this build reads");
    }
    if (key == nullptr) {
        return fail(ErrorCode::PermissionDenied, "the chunk is sealed and no key was given");
    }
    Expected<ChunkKeys, Error> keys = derive_keys(*key);
    if (!keys) {
        return make_unexpected(keys.error());
    }

    const usize body_size = stored.size() - kHeaderBytes - kTagBytes;
    Array<u8> body;
    if (Status grown = body.resize(body_size); !grown) {
        return grown;
    }
    crypto::AeadNonce nonce;
    std::memcpy(nonce.bytes, header + kNonceOffset, crypto::AeadNonce::kByteLength);
    crypto::AeadTag tag;
    std::memcpy(tag.bytes, header + kHeaderBytes + body_size, kTagBytes);
    if (Status opened =
            crypto::aead_open(keys.value().sealing, nonce, Span<const u8>(header, kHeaderBytes),
                              Span<const u8>(header + kHeaderBytes, body_size), tag, body.span());
        !opened) {
        return opened;
    }

    if (Status grown = out.resize(read_u32(header + 8)); !grown) {
        return grown;
    }
    return assets::decompress(kMethod, body.data(), body.size(), out.data(), out.size());
}

}  // namespace cy::save
