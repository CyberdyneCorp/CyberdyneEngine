// SPDX-License-Identifier: MIT
// Sealed save chunks: a confidential scope round-trips, leaves no plaintext in the store, and is
// refused — by hash when altered, as a key problem when the key differs. M11.e.

#include <cy/save/archive.h>
#include <cy/save/confidentiality.h>
#include <cy/save/storage.h>
#include <cy/test/test.h>

#include "fixtures.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

using namespace cy;
using namespace cy::save;
using namespace cy::save::test;

namespace {

constexpr RegionKey kVillage{0x0A00'0000'0000'0001ULL};
constexpr RegionKey kQuarry{0x0A00'0000'0000'0002ULL};

SaveIdentity identity() noexcept {
    SaveIdentity id;
    id.build_id = "11.5.0+confidential";
    id.project = AssetId(1, 1);
    id.save = AssetId(2, 2);
    id.campaign = AssetId(3, 3);
    return id;
}

crypto::SymmetricKey key_from(u8 seed) noexcept {
    crypto::SymmetricKey key;
    for (usize i = 0; i < crypto::SymmetricKey::kByteLength; ++i) {
        key.bytes[i] = static_cast<u8>(seed + (i * 13));
    }
    return key;
}

ArchiveConfig sealed_config(u8 seed) noexcept {
    ArchiveConfig config;
    config.retained_generations = 1;
    config.confidentiality.key = key_from(seed);
    config.confidentiality.scopes = scope_bit(Scope::World) | scope_bit(Scope::Profile);
    return config;
}

void populate(Overlay& overlay, u32 revives) {
    Health health;
    health.revives = revives;
    CY_REQUIRE(
        overlay.record_component(kVillage, entity(1), health_type(), &health, 1).has_value());
    CY_REQUIRE(
        overlay.record_component(kQuarry, entity(10), health_type(), &health, 1).has_value());
    Settings settings;
    settings.language = 0x1234'5678U;
    CY_REQUIRE(overlay.record_fragment(Scope::Profile, settings_type(), &settings, 1).has_value());
    overlay.set_simulation_point(77);
}

u32 revives_of(const Overlay& overlay, RegionKey region, PersistentId id) noexcept {
    const ComponentDelta* delta =
        overlay.find_component(region, id, reflect::TypeId(kHealthTypeId));
    if (delta == nullptr) {
        return 0xFFFF'FFFFU;
    }
    u32 value = 0;
    const Span<const u8> bytes = delta->record.bytes(reflect::FieldId(kHealthRevives));
    if (!serialize::decode_scalar(serialize::WireType::U32, bytes.data(),
                                  static_cast<u32>(bytes.size()), &value)) {
        return 0xFFFF'FFFEU;
    }
    return value;
}

std::vector<std::string> keys_under(const MemoryBackend& store, std::string_view prefix) {
    std::vector<std::string> keys;
    const auto visit = [](void* user, std::string_view key) noexcept {
        static_cast<std::vector<std::string>*>(user)->emplace_back(key);
        return true;
    };
    CY_REQUIRE(store.list(prefix, visit, &keys).has_value());
    return keys;
}

bool store_contains(const MemoryBackend& store, Span<const u8> needle) {
    for (const std::string& key : keys_under(store, "")) {
        Array<u8> bytes(test_allocator());
        CY_REQUIRE(store.read(key, bytes).has_value());
        for (usize at = 0; at + needle.size() <= bytes.size(); ++at) {
            if (std::memcmp(bytes.data() + at, needle.data(), needle.size()) == 0) {
                return true;
            }
        }
    }
    return false;
}

std::string chunk_key_of(const assets::ContentHash& hash) {
    char text[assets::ContentHash::kTextLength + 1] = {};
    hash.format(text);
    return std::string("chunks/") + text + ".cychunk";
}

}  // namespace

CY_TEST_CASE("a confidential scope round-trips sealed and leaves no plaintext in the store") {
    MemoryBackend store(test_allocator());
    SaveArchive archive(test_allocator());
    CY_REQUIRE(archive.open(store, sealed_config(1)).has_value());

    Overlay written(test_allocator());
    populate(written, 6);
    CY_REQUIRE(archive.commit(written, identity()).has_value());

    // Every chunk in the store is sealed, and the plaintext encoding of a region is nowhere in it.
    Manifest manifest(test_allocator());
    LoadReport reading;
    CY_REQUIRE(archive.read_manifest(1, manifest, reading).has_value());
    CY_REQUIRE_EQ(manifest.chunks.size(), 3U);
    for (const ChunkRef& chunk : manifest.chunks) {
        Array<u8> stored(test_allocator());
        CY_REQUIRE(store.read(chunk_key_of(chunk.hash), stored).has_value());
        CY_CHECK(is_sealed_chunk(stored.span()));
    }
    Array<u8> plain(test_allocator());
    CY_REQUIRE(encode_region(written, kVillage, plain).has_value());
    CY_REQUIRE(plain.size() > 24U);
    CY_CHECK_FALSE(store_contains(store, Span<const u8>(plain.data(), 24)));

    Overlay read(test_allocator());
    LoadReport report;
    CY_REQUIRE(archive.load(LoadPolicy(), read, report).has_value());
    CY_CHECK_FALSE(report.failed());
    CY_CHECK_EQ(revives_of(read, kVillage, entity(1)), 6U);
    CY_CHECK_EQ(revives_of(read, kQuarry, entity(10)), 6U);
    CY_CHECK(read.find_fragment(Scope::Profile, reflect::TypeId(kSettingsTypeId)) != nullptr);
    CY_CHECK_EQ(read.simulation_point(), 77U);
}

CY_TEST_CASE("only the confidential scopes are sealed") {
    MemoryBackend store(test_allocator());
    SaveArchive archive(test_allocator());
    ArchiveConfig config = sealed_config(2);
    config.confidentiality.scopes = scope_bit(Scope::Profile);
    CY_REQUIRE(archive.open(store, config).has_value());

    Overlay written(test_allocator());
    populate(written, 2);
    CY_REQUIRE(archive.commit(written, identity()).has_value());

    Manifest manifest(test_allocator());
    LoadReport reading;
    CY_REQUIRE(archive.read_manifest(1, manifest, reading).has_value());
    for (const ChunkRef& chunk : manifest.chunks) {
        Array<u8> stored(test_allocator());
        CY_REQUIRE(store.read(chunk_key_of(chunk.hash), stored).has_value());
        CY_CHECK_EQ(is_sealed_chunk(stored.span()), chunk.scope == Scope::Profile);
    }
}

CY_TEST_CASE("a tampered sealed chunk fails as corruption, named by its hash") {
    // "Encryption SHALL NOT be described as integrity": the content hash finds the damage and
    // names the chunk, before the tag is ever consulted.
    MemoryBackend store(test_allocator());
    SaveArchive archive(test_allocator());
    CY_REQUIRE(archive.open(store, sealed_config(3)).has_value());
    Overlay written(test_allocator());
    populate(written, 4);
    CY_REQUIRE(archive.commit(written, identity()).has_value());

    Manifest manifest(test_allocator());
    LoadReport reading;
    CY_REQUIRE(archive.read_manifest(1, manifest, reading).has_value());
    const ChunkRef* village = manifest.find_chunk(Scope::World, kVillage);
    CY_REQUIRE(village != nullptr);
    CY_REQUIRE(store.corrupt(chunk_key_of(village->hash)).has_value());

    Overlay read(test_allocator());
    LoadReport report;
    CY_REQUIRE_FALSE(archive.load(LoadPolicy(), read, report).has_value());
    CY_CHECK(report.failure == LoadFailure::CorruptChunk);
    CY_CHECK(report.chunk == village->hash);
    CY_CHECK_EQ(read.region_count(), 0U);  // nothing invented, nothing half-restored

    // The same with hashing on load switched off: a sealed chunk is checked against its name
    // regardless, so the answer does not turn into a key problem.
    SaveArchive unverified(test_allocator());
    ArchiveConfig config = sealed_config(3);
    config.verify_on_load = false;
    CY_REQUIRE(unverified.open(store, config).has_value());
    LoadReport second;
    CY_REQUIRE_FALSE(unverified.load(LoadPolicy(), read, second).has_value());
    CY_CHECK(second.failure == LoadFailure::CorruptChunk);
    CY_CHECK(second.chunk == village->hash);
}

CY_TEST_CASE("a sealed save opened with another key is refused, and restores nothing") {
    MemoryBackend store(test_allocator());
    SaveArchive archive(test_allocator());
    CY_REQUIRE(archive.open(store, sealed_config(4)).has_value());
    Overlay written(test_allocator());
    populate(written, 9);
    CY_REQUIRE(archive.commit(written, identity()).has_value());

    SaveArchive other(test_allocator());
    CY_REQUIRE(other.open(store, sealed_config(5)).has_value());
    Overlay read(test_allocator());
    LoadReport report;
    const Status refused = other.load(LoadPolicy(), read, report);
    CY_REQUIRE_FALSE(refused.has_value());
    CY_CHECK(refused.error().code == ErrorCode::PermissionDenied);
    CY_CHECK(report.failure == LoadFailure::KeyRejected);
    CY_CHECK_FALSE(report.chunk.is_zero());
    CY_CHECK_EQ(read.region_count(), 0U);

    // And with no confidentiality configured at all.
    SaveArchive plain(test_allocator());
    CY_REQUIRE(plain.open(store).has_value());
    LoadReport unkeyed;
    CY_REQUIRE_FALSE(plain.load(LoadPolicy(), read, unkeyed).has_value());
    CY_CHECK(unkeyed.failure == LoadFailure::KeyRejected);
}

CY_TEST_CASE("an unchanged confidential region seals to the same chunk and is not rewritten") {
    // Content addressing survives sealing: the nonce is derived from the chunk, so a region that
    // did not change has the same sealed bytes and the same name, and a commit writes it once.
    MemoryBackend store(test_allocator());
    SaveArchive archive(test_allocator());
    ArchiveConfig config = sealed_config(6);
    config.retained_generations = 3;
    CY_REQUIRE(archive.open(store, config).has_value());

    Overlay overlay(test_allocator());
    populate(overlay, 1);
    CY_REQUIRE(archive.commit(overlay, identity()).has_value());
    const std::vector<std::string> first = keys_under(store, "chunks/");

    Health health;
    health.revives = 2;  // only the village changes
    CY_REQUIRE(
        overlay.record_component(kVillage, entity(1), health_type(), &health, 1).has_value());
    CY_REQUIRE(archive.commit(overlay, identity()).has_value());
    const std::vector<std::string> second = keys_under(store, "chunks/");
    CY_CHECK_EQ(second.size(), first.size() + 1);

    Manifest one(test_allocator());
    Manifest two(test_allocator());
    LoadReport reading;
    CY_REQUIRE(archive.read_manifest(1, one, reading).has_value());
    CY_REQUIRE(archive.read_manifest(2, two, reading).has_value());
    CY_CHECK(one.find_chunk(Scope::World, kQuarry)->hash ==
             two.find_chunk(Scope::World, kQuarry)->hash);
    CY_CHECK(one.find_chunk(Scope::World, kVillage)->hash !=
             two.find_chunk(Scope::World, kVillage)->hash);
}

CY_TEST_CASE("a confidential journal entry is sealed and replays") {
    MemoryBackend store(test_allocator());
    SaveArchive archive(test_allocator());
    CY_REQUIRE(archive.open(store, sealed_config(7)).has_value());
    Overlay overlay(test_allocator());
    populate(overlay, 1);
    CY_REQUIRE(archive.commit(overlay, identity()).has_value());
    overlay.clear_dirty();

    Health health;
    health.revives = 8;
    CY_REQUIRE(
        overlay.record_component(kQuarry, entity(10), health_type(), &health, 1).has_value());
    CY_REQUIRE(archive.append_journal(overlay).has_value());

    const std::vector<std::string> journal = keys_under(store, "journal/");
    CY_REQUIRE_EQ(journal.size(), 1U);
    Array<u8> entry(test_allocator());
    CY_REQUIRE(store.read(journal[0], entry).has_value());
    CY_CHECK(is_sealed_chunk(entry.span()));

    Overlay read(test_allocator());
    LoadReport report;
    CY_REQUIRE(archive.load(LoadPolicy(), read, report).has_value());
    CY_CHECK_EQ(revives_of(read, kQuarry, entity(10)), 8U);
}

CY_TEST_CASE("a sealed chunk is compressed before it is sealed") {
    // "applied after compression": ciphertext does not compress, so a chunk sealed first would be
    // at least its own size. Sealed after compression it is smaller than the plaintext.
    Array<u8> plain(test_allocator());
    CY_REQUIRE(plain.resize(8192).has_value());
    for (usize i = 0; i < plain.size(); ++i) {
        plain[i] = static_cast<u8>((i / 64) % 7);
    }
    const crypto::SymmetricKey key = key_from(8);
    Array<u8> sealed(test_allocator());
    CY_REQUIRE(seal_chunk(key, plain.span(), sealed).has_value());
    CY_CHECK(is_sealed_chunk(sealed.span()));
    CY_CHECK(sealed.size() < plain.size() / 8);

    Array<u8> opened(test_allocator());
    CY_REQUIRE(open_sealed_chunk(&key, sealed.span(), opened).has_value());
    CY_REQUIRE_EQ(opened.size(), plain.size());
    CY_CHECK(std::memcmp(opened.data(), plain.data(), plain.size()) == 0);

    // The header is authenticated too: a recorded size that was edited does not open.
    sealed[8] ^= 0x01;
    const Status refused = open_sealed_chunk(&key, sealed.span(), opened);
    CY_REQUIRE_FALSE(refused.has_value());
    CY_CHECK(refused.error().code == ErrorCode::PermissionDenied);
    CY_CHECK_FALSE(open_sealed_chunk(nullptr, sealed.span(), opened).has_value());
}
