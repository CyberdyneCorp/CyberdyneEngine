// SPDX-License-Identifier: MIT
// `.cypak` encryption and per-entry LZ4 and Deflate: the parts of "Package format" and
// "Compression and cryptography" that M11.e built over `core/crypto` and the two new codecs.
//
// Every encrypted package here is written by the real writer and read by the real reader. The
// refusals are the point: a package read without its key, with the wrong key, or after a byte of
// it changed must fail, and must say which of those it was as far as the format can know.

#include "temp_dir.h"

#include <cy/core/assets/package.h>
#include <cy/test/test.h>

#include <cstring>
#include <string>
#include <string_view>

using namespace cy::assets;
using cy::u32;
using cy::u64;
using cy::u8;
using cy::usize;

namespace {

/// Compressible bytes with a recognisable marker every kilobyte, so a test can ask whether the
/// plaintext appears anywhere in the file.
constexpr std::string_view kMarker = "PLAINTEXT-MARKER";

cy::Array<u8> marked_corpus(usize size, u8 seed) {
    cy::Array<u8> bytes;
    CY_REQUIRE(bytes.resize(size).has_value());
    for (usize i = 0; i < size; ++i) {
        bytes[i] = static_cast<u8>(((i / 32) * 5) + (i % 11) + seed);
    }
    for (usize at = 0; at + kMarker.size() <= size; at += 1024) {
        std::memcpy(bytes.data() + at, kMarker.data(), kMarker.size());
    }
    return bytes;
}

bool contains(const cy::Array<u8>& haystack, const void* needle, usize size) {
    if (haystack.size() < size) {
        return false;
    }
    for (usize at = 0; at + size <= haystack.size(); ++at) {
        if (std::memcmp(haystack.data() + at, needle, size) == 0) {
            return true;
        }
    }
    return false;
}

cy::crypto::SymmetricKey project_key(u8 seed) {
    cy::crypto::SymmetricKey key;
    for (usize i = 0; i < cy::crypto::SymmetricKey::kByteLength; ++i) {
        key.bytes[i] = static_cast<u8>(seed + (i * 7));
    }
    return key;
}

PackageOpenOptions keyed(const cy::crypto::SymmetricKey* key) {
    PackageOpenOptions options;
    options.key = key;
    options.verify_on_read = true;
    return options;
}

PackageWriter::EntryOptions with_method(CompressionMethod method,
                                        u32 frame_bytes = kDefaultFrameBytes) {
    PackageWriter::EntryOptions options;
    options.method = method;
    options.method_is_explicit = true;
    options.frame_bytes = frame_bytes;
    return options;
}

/// One package with an LZ4 entry and a Zstd entry, written under `encryption` (or in the clear).
struct SealedPackage {
    cy::AssetId fast = mint_asset_id();
    cy::AssetId dense = mint_asset_id();
    cy::Array<u8> fast_bytes = marked_corpus(usize{300} * 1024, 1);
    cy::Array<u8> dense_bytes = marked_corpus(usize{70} * 1024, 2);

    void write(const std::string& path, const PackageEncryption* encryption) const {
        PackageWriter writer;
        PackageManifest manifest;
        CY_REQUIRE(manifest.set_build_id("sealed").has_value());
        CY_REQUIRE(writer.set_manifest(manifest).has_value());
        if (encryption != nullptr) {
            CY_REQUIRE(writer.set_encryption(*encryption).has_value());
        }
        CY_REQUIRE(writer
                       .add(fast, VariantKey::any(), fast_bytes.span(),
                            with_method(CompressionMethod::Lz4, 16 * 1024))
                       .has_value());
        CY_REQUIRE(writer
                       .add(dense, VariantKey::any(), dense_bytes.span(),
                            with_method(CompressionMethod::Zstd))
                       .has_value());
        CY_REQUIRE(writer.write(path.c_str()).has_value());
    }
};

PackageEncryption encryption_with(const cy::crypto::SymmetricKey& key, bool directory,
                                  bool payload) {
    PackageEncryption encryption;
    encryption.key = key;
    encryption.directory = directory;
    encryption.payload = payload;
    return encryption;
}

/// Every entry of `package` reads back whole and verified from the package at `path`.
void check_reads_back(const SealedPackage& package, const std::string& path,
                      const cy::crypto::SymmetricKey* key) {
    auto reader = PackageReader::open(path.c_str(), keyed(key));
    CY_REQUIRE(reader.has_value());
    for (const auto& [id, bytes] : {std::pair{package.fast, &package.fast_bytes},
                                    std::pair{package.dense, &package.dense_bytes}}) {
        const PackageEntry* entry = reader.value()->find(id, VariantKey::any());
        CY_REQUIRE(entry != nullptr);
        cy::Array<u8> payload;
        CY_REQUIRE(reader.value()->read_entry(*entry, payload, nullptr).has_value());
        CY_REQUIRE_EQ(payload.size(), bytes->size());
        CY_CHECK(std::memcmp(payload.data(), bytes->data(), bytes->size()) == 0);
    }
    CY_CHECK_EQ(reader.value()->integrity_failures(), 0u);
}

/// Flip one bit of the file at `offset`.
void flip_byte(const std::string& path, u64 offset) {
    cy::Array<u8> file;
    CY_REQUIRE(fs::read_whole(path.c_str(), file).has_value());
    CY_REQUIRE(offset < file.size());
    file[static_cast<usize>(offset)] ^= 0x01;
    CY_REQUIRE(fs::write_atomic(path.c_str(), file.data(), file.size()).has_value());
}

}  // namespace

CY_TEST_CASE("An encrypted package reads back with its key, and is refused without it") {
    const test::TempDir directory("package_sealed_round_trip");
    const std::string path = directory.file("sealed.cypak");
    const SealedPackage package;
    const cy::crypto::SymmetricKey key = project_key(11);
    const PackageEncryption encryption = encryption_with(key, true, true);
    package.write(path, &encryption);

    check_reads_back(package, path, &key);

    // Without a key, and with somebody else's: both refused at open, before any table is read.
    const auto without = PackageReader::open(path.c_str(), keyed(nullptr));
    CY_REQUIRE_FALSE(without.has_value());
    CY_CHECK(without.error().code == cy::ErrorCode::PermissionDenied);

    const cy::crypto::SymmetricKey wrong = project_key(12);
    const auto mismatched = PackageReader::open(path.c_str(), keyed(&wrong));
    CY_REQUIRE_FALSE(mismatched.has_value());
    CY_CHECK(mismatched.error().code == cy::ErrorCode::PermissionDenied);
}

CY_TEST_CASE("Each encryption flag is a capability on its own") {
    const test::TempDir directory("package_sealed_flags");
    const SealedPackage package;
    const cy::crypto::SymmetricKey key = project_key(21);

    const std::string payload_only = directory.file("payload.cypak");
    const PackageEncryption sealed_payload = encryption_with(key, false, true);
    package.write(payload_only, &sealed_payload);
    check_reads_back(package, payload_only, &key);

    const std::string directory_only = directory.file("directory.cypak");
    const PackageEncryption sealed_directory = encryption_with(key, true, false);
    package.write(directory_only, &sealed_directory);
    check_reads_back(package, directory_only, &key);

    auto payload_reader = PackageReader::open(payload_only.c_str(), keyed(&key));
    auto directory_reader = PackageReader::open(directory_only.c_str(), keyed(&key));
    CY_REQUIRE(payload_reader.has_value());
    CY_REQUIRE(directory_reader.has_value());
    CY_CHECK(payload_reader.value()->flags() == PackageFlags::EncryptedPayload);
    CY_CHECK(directory_reader.value()->flags() == PackageFlags::EncryptedDirectory);

    // A sealed directory hides which assets a package holds; an open one does not.
    cy::Array<u8> payload_file;
    cy::Array<u8> directory_file;
    CY_REQUIRE(fs::read_whole(payload_only.c_str(), payload_file).has_value());
    CY_REQUIRE(fs::read_whole(directory_only.c_str(), directory_file).has_value());
    u8 id_bytes[8];
    const u64 high = package.fast.high();
    for (usize i = 0; i < 8; ++i) {
        id_bytes[i] = static_cast<u8>(high >> (i * 8));
    }
    CY_CHECK(contains(payload_file, id_bytes, sizeof(id_bytes)));
    CY_CHECK_FALSE(contains(directory_file, id_bytes, sizeof(id_bytes)));

    // And the converse for the payload: in the clear without the flag, sealed with it.
    CY_CHECK(contains(directory_file, kMarker.data(), kMarker.size()));
    CY_CHECK_FALSE(contains(payload_file, kMarker.data(), kMarker.size()));

    PackageWriter refused;
    CY_CHECK_FALSE(refused.set_encryption(encryption_with(key, false, false)).has_value());
}

CY_TEST_CASE("Encryption is applied after compression") {
    // `core-assets-and-io` — "Where encryption is used it SHALL be applied after compression."
    // Ciphertext does not compress, so a package encrypted first would be as large as its input.
    // Sealed, the payload is the compressed size plus one tag per frame, and no plaintext is left.
    const test::TempDir directory("package_sealed_after_compression");
    const std::string clear_path = directory.file("clear.cypak");
    const std::string sealed_path = directory.file("sealed.cypak");
    const SealedPackage package;
    const cy::crypto::SymmetricKey key = project_key(31);
    const PackageEncryption encryption = encryption_with(key, true, true);
    package.write(clear_path, nullptr);
    package.write(sealed_path, &encryption);

    auto clear = PackageReader::open(clear_path.c_str(), keyed(nullptr));
    auto sealed = PackageReader::open(sealed_path.c_str(), keyed(&key));
    CY_REQUIRE(clear.has_value());
    CY_REQUIRE(sealed.has_value());
    const PackageEntry* clear_entry = clear.value()->find(package.fast, VariantKey::any());
    const PackageEntry* sealed_entry = sealed.value()->find(package.fast, VariantKey::any());
    CY_REQUIRE(clear_entry != nullptr);
    CY_REQUIRE(sealed_entry != nullptr);
    const PackageChunk* clear_chunk = clear.value()->chunk_of(*clear_entry);
    const PackageChunk* sealed_chunk = sealed.value()->chunk_of(*sealed_entry);
    CY_REQUIRE(clear_chunk != nullptr);
    CY_REQUIRE(sealed_chunk != nullptr);

    CY_CHECK(clear_chunk->stored_size < package.fast_bytes.size() / 2);
    CY_CHECK_EQ(sealed_chunk->stored_size,
                clear_chunk->stored_size + (u64{sealed_chunk->frame_count} * 16));

    cy::Array<u8> clear_file;
    cy::Array<u8> sealed_file;
    CY_REQUIRE(fs::read_whole(clear_path.c_str(), clear_file).has_value());
    CY_REQUIRE(fs::read_whole(sealed_path.c_str(), sealed_file).has_value());
    // Compression alone leaves literal runs of the marker in the file; sealing leaves none.
    CY_CHECK(contains(clear_file, kMarker.data(), kMarker.size()));
    CY_CHECK_FALSE(contains(sealed_file, kMarker.data(), kMarker.size()));
}

CY_TEST_CASE("A partial read of an encrypted entry opens only the frames it covers") {
    const test::TempDir directory("package_sealed_partial");
    const std::string path = directory.file("sealed.cypak");
    const SealedPackage package;
    const cy::crypto::SymmetricKey key = project_key(41);
    const PackageEncryption encryption = encryption_with(key, true, true);
    package.write(path, &encryption);

    PackageOpenOptions options = keyed(&key);
    options.map_file = false;
    auto reader = PackageReader::open(path.c_str(), options);
    CY_REQUIRE(reader.has_value());
    const PackageEntry* entry = reader.value()->find(package.fast, VariantKey::any());
    CY_REQUIRE(entry != nullptr);

    // 16 KiB frames; one window inside frame 9.
    const u64 offset = (u64{16} * 1024 * 9) + 300;
    u8 window[2000] = {};
    u64 bytes_from_disk = 0;
    u32 frames_touched = 0;
    CY_REQUIRE(reader.value()
                   ->read_entry_range(*entry, offset, window, sizeof(window), &bytes_from_disk,
                                      &frames_touched)
                   .has_value());
    CY_CHECK(std::memcmp(window, package.fast_bytes.data() + offset, sizeof(window)) == 0);
    CY_CHECK_EQ(frames_touched, 1u);
    const PackageChunk* chunk = reader.value()->chunk_of(*entry);
    CY_REQUIRE(chunk != nullptr);
    const FrameIndexEntry& frame = reader.value()->frames_of(*chunk)[9];
    CY_CHECK_EQ(bytes_from_disk, u64{frame.compressed_size} + 16);
}

CY_TEST_CASE("A tampered sealed frame fails as an integrity error") {
    const test::TempDir directory("package_sealed_tampered");
    const std::string path = directory.file("sealed.cypak");
    const SealedPackage package;
    const cy::crypto::SymmetricKey key = project_key(51);
    const PackageEncryption encryption = encryption_with(key, true, true);
    package.write(path, &encryption);

    u64 target = 0;
    {
        auto reader = PackageReader::open(path.c_str(), keyed(&key));
        CY_REQUIRE(reader.has_value());
        const PackageEntry* entry = reader.value()->find(package.dense, VariantKey::any());
        CY_REQUIRE(entry != nullptr);
        target = reader.value()->chunk_of(*entry)->offset + 5;
    }
    flip_byte(path, target);

    // The header still opens — the key is right — and the altered frame does not.
    auto reader = PackageReader::open(path.c_str(), keyed(&key));
    CY_REQUIRE(reader.has_value());
    const PackageEntry* entry = reader.value()->find(package.dense, VariantKey::any());
    CY_REQUIRE(entry != nullptr);
    cy::Array<u8> payload;
    const cy::Status refused = reader.value()->read_entry(*entry, payload, nullptr);
    CY_REQUIRE_FALSE(refused.has_value());
    CY_CHECK(refused.error().code == cy::ErrorCode::Io);
    CY_CHECK_EQ(reader.value()->integrity_failures(), 1u);

    // The untouched entry still reads: one altered frame does not poison the package.
    const PackageEntry* other = reader.value()->find(package.fast, VariantKey::any());
    CY_REQUIRE(other != nullptr);
    CY_CHECK(reader.value()->read_entry(*other, payload, nullptr).has_value());
}

CY_TEST_CASE("An altered header or directory of an encrypted package is refused at open") {
    const test::TempDir directory("package_sealed_header");
    const SealedPackage package;
    const cy::crypto::SymmetricKey key = project_key(61);
    const PackageEncryption encryption = encryption_with(key, true, true);

    // The header's manifest size, one byte of it: the header tag covers every header byte.
    const std::string header_path = directory.file("header.cypak");
    package.write(header_path, &encryption);
    flip_byte(header_path, 96);
    const auto header_refused = PackageReader::open(header_path.c_str(), keyed(&key));
    CY_REQUIRE_FALSE(header_refused.has_value());
    CY_CHECK(header_refused.error().code == cy::ErrorCode::PermissionDenied);

    // A byte inside the sealed directory: the header opens, the directory does not.
    const std::string directory_path = directory.file("directory.cypak");
    package.write(directory_path, &encryption);
    cy::Array<u8> file;
    CY_REQUIRE(fs::read_whole(directory_path.c_str(), file).has_value());
    u64 directory_offset = 0;
    for (usize i = 0; i < 8; ++i) {
        directory_offset |= u64{file[24 + i]} << (i * 8);
    }
    flip_byte(directory_path, directory_offset + 3);
    const auto directory_refused = PackageReader::open(directory_path.c_str(), keyed(&key));
    CY_REQUIRE_FALSE(directory_refused.has_value());
    CY_CHECK(directory_refused.error().code == cy::ErrorCode::Io);
}

CY_TEST_CASE("An encrypted entry is never memory-mapped") {
    const test::TempDir directory("package_sealed_mapping");
    const std::string path = directory.file("sealed.cypak");
    const cy::AssetId id = mint_asset_id();
    const cy::Array<u8> bytes = marked_corpus(8192, 3);
    const cy::crypto::SymmetricKey key = project_key(71);
    {
        PackageWriter writer;
        CY_REQUIRE(writer.set_encryption(encryption_with(key, false, true)).has_value());
        PackageWriter::EntryOptions options = with_method(CompressionMethod::None);
        options.align_for_mapping = true;
        CY_REQUIRE(writer.add(id, VariantKey::any(), bytes.span(), options).has_value());
        CY_REQUIRE(writer.write(path.c_str()).has_value());
    }
    auto reader = PackageReader::open(path.c_str(), keyed(&key));
    CY_REQUIRE(reader.has_value());
    CY_CHECK_FALSE(has_flag(reader.value()->flags(), PackageFlags::ChunkAligned));
    const PackageEntry* entry = reader.value()->find(id, VariantKey::any());
    CY_REQUIRE(entry != nullptr);
    const auto mapped = reader.value()->map_entry(*entry);
    CY_REQUIRE_FALSE(mapped.has_value());
    CY_CHECK(mapped.error().code == cy::ErrorCode::Unsupported);

    cy::Array<u8> payload;
    CY_REQUIRE(reader.value()->read_entry(*entry, payload, nullptr).has_value());
    CY_CHECK(std::memcmp(payload.data(), bytes.data(), bytes.size()) == 0);
}

CY_TEST_CASE("LZ4 and Deflate entries round-trip through a package and read partially") {
    // `core-assets-and-io` — "Package format": per-entry compression, selectable between none,
    // LZ4 and Zstd, with seekable framing. Deflate is selectable the same way.
    const test::TempDir directory("package_codecs");
    const std::string path = directory.file("codecs.cypak");
    const cy::AssetId lz4 = mint_asset_id();
    const cy::AssetId deflate = mint_asset_id();
    const cy::Array<u8> bytes = marked_corpus(usize{256} * 1024, 4);
    {
        PackageWriter writer;
        CY_REQUIRE(writer
                       .add(lz4, VariantKey::any(), bytes.span(),
                            with_method(CompressionMethod::Lz4, 32 * 1024))
                       .has_value());
        // A different variant of the same bytes would deduplicate into one chunk; a different
        // payload keeps the Deflate entry its own chunk.
        const cy::Array<u8> other = marked_corpus(usize{256} * 1024, 5);
        CY_REQUIRE(writer
                       .add(deflate, VariantKey::any(), other.span(),
                            with_method(CompressionMethod::Deflate, 32 * 1024))
                       .has_value());
        CY_REQUIRE(writer.write(path.c_str()).has_value());
    }

    PackageOpenOptions options = keyed(nullptr);
    options.map_file = false;
    auto reader = PackageReader::open(path.c_str(), options);
    CY_REQUIRE(reader.has_value());
    for (const cy::AssetId id : {lz4, deflate}) {
        const PackageEntry* entry = reader.value()->find(id, VariantKey::any());
        CY_REQUIRE(entry != nullptr);
        const PackageChunk* chunk = reader.value()->chunk_of(*entry);
        CY_REQUIRE(chunk != nullptr);
        CY_CHECK(chunk->method ==
                 (id == lz4 ? CompressionMethod::Lz4 : CompressionMethod::Deflate));
        CY_CHECK(chunk->stored_size < entry->uncompressed_size / 2);

        cy::Array<u8> payload;
        CY_REQUIRE(reader.value()->read_entry(*entry, payload, nullptr).has_value());
        CY_CHECK_EQ(payload.size(), entry->uncompressed_size);

        u8 window[1000] = {};
        u32 frames_touched = 0;
        CY_REQUIRE(reader.value()
                       ->read_entry_range(*entry, u64{32} * 1024 * 5, window, sizeof(window),
                                          nullptr, &frames_touched)
                       .has_value());
        CY_CHECK_EQ(frames_touched, 1u);
        CY_CHECK(std::memcmp(window, payload.data() + (usize{32} * 1024 * 5), sizeof(window)) == 0);
    }
}
