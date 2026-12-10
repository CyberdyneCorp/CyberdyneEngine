// Reading a `.cypak`. Task 3.3.3 — the read path, which is all of the package format M1 owns.

#include <cy/core/assets/package.h>

#include <cy/core/assets/diagnostics.h>
#include <cy/core/base/assert.h>
#include <cy/core/memory/scope.h>

#include "package_format.h"
#include "package_manifest.h"

#include <algorithm>
#include <cstring>

namespace cy::assets {
namespace {

/// Where `decompress_range` reaches the stored bytes of one chunk's frames: the file (mapped or
/// not) at the chunk's base offset, or a copy of the stored chunk already in memory. The offsets in
/// a frame index are relative to the chunk, so the base is added here rather than in the codec.
///
/// With `key` set, each frame is sealed: `size` ciphertext bytes followed by a tag, opened into
/// the codec's buffer with the nonce its absolute offset names. A frame that does not open has been
/// altered — the key itself was checked when the package was opened.
struct ChunkFrameSource {
    File* file = nullptr;
    const MappedFile* mapping = nullptr;
    Span<const u8> memory;
    bool from_memory = false;
    u64 base = 0;
    u64* bytes_from_disk = nullptr;
    const crypto::SymmetricKey* key = nullptr;
    Array<u8> sealed;
};

Status fetch_stored(ChunkFrameSource& source, u64 offset, void* destination, usize size) noexcept {
    if (source.from_memory) {
        if (offset > source.memory.size() || size > source.memory.size() - offset) {
            return fail(ErrorCode::OutOfRange, "a frame lies past the stored payload");
        }
        std::memcpy(destination, source.memory.data() + offset, size);
        return ok();
    }
    if (source.bytes_from_disk != nullptr) {
        *source.bytes_from_disk += size;
    }
    const u64 absolute = source.base + offset;
    if (source.mapping != nullptr && source.mapping->is_mapped()) {
        if (absolute + size > source.mapping->size()) {
            return fail(ErrorCode::OutOfRange, "a frame lies past the end of the package");
        }
        std::memcpy(destination, source.mapping->data() + absolute, size);
        return ok();
    }
    Expected<usize, Error> read = source.file->read_at(absolute, destination, size);
    if (!read) {
        return make_unexpected(read.error());
    }
    if (read.value() != size) {
        return fail(ErrorCode::Io, "the package is shorter than its directory claims");
    }
    return ok();
}

Status read_frame(void* user, u64 offset, void* destination, usize size) noexcept {
    auto* source = static_cast<ChunkFrameSource*>(user);
    if (source->key == nullptr) {
        return fetch_stored(*source, offset, destination, size);
    }
    if (Status grown = source->sealed.resize(size + format::kSealBytes); !grown) {
        return grown;
    }
    if (Status read = fetch_stored(*source, offset, source->sealed.data(), source->sealed.size());
        !read) {
        return read;
    }
    crypto::AeadTag tag;
    std::memcpy(tag.bytes, source->sealed.data() + size, format::kSealBytes);
    const crypto::AeadNonce nonce =
        format::make_nonce(format::NonceDomain::Payload, source->base + offset);
    if (Status opened =
            crypto::aead_open(*source->key, nonce, {}, Span<const u8>(source->sealed.data(), size),
                              tag, Span<u8>(static_cast<u8*>(destination), size));
        !opened) {
        counters::record_integrity_failure();
        return fail(ErrorCode::Io, "a sealed payload frame does not authenticate: it was altered");
    }
    return ok();
}

/// Read a table of `count` fixed-size records at `offset` into `out`.
Status read_table(File& file, u64 offset, u32 count, usize record_bytes, Array<u8>& out) noexcept {
    if (Status grown = out.resize(static_cast<usize>(count) * record_bytes); !grown) {
        return grown;
    }
    if (out.empty()) {
        return ok();
    }
    Expected<usize, Error> got = file.read_at(offset, out.data(), out.size());
    if (!got) {
        return make_unexpected(got.error());
    }
    if (got.value() != out.size()) {
        return fail(ErrorCode::Io, "the package is shorter than its tables claim");
    }
    return ok();
}

format::Layout parse_layout(const u8 (&header)[format::kHeaderBytes]) noexcept {
    format::Layout layout;
    std::memcpy(layout.header, header, format::kHeaderBytes);
    layout.flags = format::read_u32(header + format::header::kFlags);
    layout.payload_offset = format::read_u64(header + format::header::kPayloadOffset);
    layout.directory_offset = format::read_u64(header + format::header::kDirectoryOffset);
    layout.directory_count = format::read_u32(header + format::header::kDirectoryCount);
    layout.chunk_offset = format::read_u64(header + format::header::kChunkOffset);
    layout.chunk_count = format::read_u32(header + format::header::kChunkCount);
    layout.frame_offset = format::read_u64(header + format::header::kFrameOffset);
    layout.frame_count = format::read_u32(header + format::header::kFrameCount);
    layout.dependency_offset = format::read_u64(header + format::header::kDependencyOffset);
    layout.dependency_count = format::read_u32(header + format::header::kDependencyCount);
    layout.manifest_offset = format::read_u64(header + format::header::kManifestOffset);
    layout.manifest_size = format::read_u32(header + format::header::kManifestSize);
    layout.file_size = format::read_u64(header + format::header::kFileSize);
    return layout;
}

/// The bytes the directory occupies: its records, and its tag when it is sealed.
u64 directory_bytes(const format::Layout& layout) noexcept {
    const bool sealed =
        has_flag(static_cast<PackageFlags>(layout.flags), PackageFlags::EncryptedDirectory);
    return (static_cast<u64>(layout.directory_count) * format::kEntryBytes) +
           (sealed ? format::kSealBytes : 0);
}

/// Every table must lie inside the file. Checked before anything is read, because a table offset
/// taken from a corrupt header is exactly how a reader is steered out of its own buffer.
bool tables_fit(const format::Layout& layout) noexcept {
    const auto within = [total = layout.file_size](u64 offset, u64 bytes) noexcept {
        return offset <= total && bytes <= total - offset;
    };
    return within(layout.directory_offset, directory_bytes(layout)) &&
           within(layout.chunk_offset,
                  static_cast<u64>(layout.chunk_count) * format::kChunkBytes) &&
           within(layout.frame_offset,
                  static_cast<u64>(layout.frame_count) * format::kFrameBytes) &&
           within(layout.dependency_offset,
                  static_cast<u64>(layout.dependency_count) * format::kDependencyBytes) &&
           within(layout.manifest_offset, layout.manifest_size);
}

bool is_encrypted(const format::Layout& layout) noexcept {
    const auto flags = static_cast<PackageFlags>(layout.flags);
    return has_flag(flags, PackageFlags::EncryptedDirectory) ||
           has_flag(flags, PackageFlags::EncryptedPayload);
}

}  // namespace

PackageReader::~PackageReader() = default;

Status PackageReader::read_layout(format::Layout& layout) noexcept {
    Expected<u64, Error> file_size = file_.size();
    if (!file_size) {
        return make_unexpected(file_size.error());
    }
    if (file_size.value() < format::kHeaderBytes) {
        return fail(ErrorCode::Io, "the file is too short to be a package");
    }
    u8 header[format::kHeaderBytes] = {};
    Expected<usize, Error> read = file_.read_at(0, header, sizeof(header));
    if (!read) {
        return make_unexpected(read.error());
    }
    if (read.value() != sizeof(header) ||
        std::memcmp(header, kPackageMagic, sizeof(kPackageMagic)) != 0) {
        return fail(ErrorCode::InvalidArgument, "the file does not begin with the package magic");
    }
    if (format::read_u32(header + format::header::kFormatVersion) != kPackageFormatVersion) {
        return fail(ErrorCode::Unsupported,
                    "the package's container format version is not the one this engine reads");
    }
    layout = parse_layout(header);
    if (layout.file_size != file_size.value()) {
        return fail(ErrorCode::Io,
                    "the package's recorded size does not match the file; it is truncated or "
                    "appended to");
    }
    return ok();
}

Status PackageReader::unlock(const format::Layout& layout,
                             const crypto::SymmetricKey* project_key) noexcept {
    if (!is_encrypted(layout)) {
        return ok();
    }
    if (project_key == nullptr) {
        return fail(ErrorCode::PermissionDenied, "the package is encrypted and no key was given");
    }
    if (layout.file_size < format::kHeaderBytes + format::kEncryptionRecordBytes) {
        return fail(ErrorCode::Io, "the package is too short to hold its encryption record");
    }
    u8 record[format::kEncryptionRecordBytes] = {};
    Expected<usize, Error> read = file_.read_at(format::kHeaderBytes, record, sizeof(record));
    if (!read) {
        return make_unexpected(read.error());
    }
    Expected<crypto::SymmetricKey, Error> key = format::package_key(*project_key, record);
    if (!key) {
        return make_unexpected(key.error());
    }
    // The header tag: an empty message whose associated data is the header and the salt. It is
    // what turns a wrong key — or a header somebody edited — into a refusal here, before any table
    // offset the header carries has been trusted.
    u8 associated[format::kHeaderBytes + format::kSaltBytes] = {};
    format::header_associated_data(layout.header, record, associated);
    crypto::AeadTag tag;
    std::memcpy(tag.bytes, record + format::kSaltBytes, format::kSealBytes);
    if (Status opened =
            crypto::aead_open(key.value(), format::make_nonce(format::NonceDomain::Header, 0),
                              Span<const u8>(associated), {}, tag, {});
        !opened) {
        return fail(ErrorCode::PermissionDenied,
                    "the key does not open this package, or its header was altered");
    }
    key_ = key.value();
    return ok();
}

Status PackageReader::read_manifest_text(const format::Layout& layout) noexcept {
    if (layout.manifest_size == 0) {
        return ok();
    }
    Array<char> text;
    if (Status grown = text.resize(layout.manifest_size); !grown) {
        return grown;
    }
    Expected<usize, Error> got = file_.read_at(layout.manifest_offset, text.data(), text.size());
    if (!got) {
        return make_unexpected(got.error());
    }
    Expected<PackageManifest, Error> manifest =
        parse_package_manifest(std::string_view(text.data(), text.size()));
    if (!manifest) {
        return make_unexpected(manifest.error());
    }
    manifest_ = manifest.value();
    return ok();
}

Status PackageReader::read_chunk_table(const format::Layout& layout, Array<u8>& table) noexcept {
    if (Status read =
            read_table(file_, layout.chunk_offset, layout.chunk_count, format::kChunkBytes, table);
        !read) {
        return read;
    }
    if (Status grown = chunks_.resize(layout.chunk_count); !grown) {
        return grown;
    }
    const auto within = [total = layout.file_size](u64 offset, u64 bytes) noexcept {
        return offset <= total && bytes <= total - offset;
    };
    for (u32 index = 0; index < layout.chunk_count; ++index) {
        const u8* record = table.data() + (static_cast<usize>(index) * format::kChunkBytes);
        PackageChunk& chunk = chunks_[index];
        std::memcpy(chunk.hash.bytes, record, ContentHash::kByteLength);
        chunk.offset = format::read_u64(record + 32);
        chunk.stored_size = format::read_u64(record + 40);
        chunk.uncompressed_size = format::read_u64(record + 48);
        chunk.frame_bytes = format::read_u32(record + 56);
        chunk.frame_first = format::read_u32(record + 60);
        chunk.frame_count = format::read_u32(record + 64);
        chunk.method = static_cast<CompressionMethod>(format::read_u8(record + 68));
        chunk.aligned = format::read_u8(record + 69) != 0;
        if (!within(chunk.offset, chunk.stored_size) || chunk.frame_first > layout.frame_count ||
            chunk.frame_count > layout.frame_count - chunk.frame_first) {
            return fail(ErrorCode::Io, "a chunk record points outside the package");
        }
    }
    return ok();
}

Status PackageReader::open_directory(const format::Layout& layout, Array<u8>& table) noexcept {
    if (!has_flag(flags_, PackageFlags::EncryptedDirectory)) {
        return ok();
    }
    // The directory's tag follows its records; `tables_fit` counted it.
    crypto::AeadTag tag;
    const u64 tag_offset = layout.directory_offset + table.size();
    Expected<usize, Error> got = file_.read_at(tag_offset, tag.bytes, sizeof(tag.bytes));
    if (!got) {
        return make_unexpected(got.error());
    }
    if (Status opened = crypto::aead_open(
            key_, format::make_nonce(format::NonceDomain::Directory, layout.directory_offset), {},
            table.span(), tag, table.span());
        !opened) {
        ++integrity_failures_;
        counters::record_integrity_failure();
        return fail(ErrorCode::Io, "the sealed directory does not authenticate: it was altered");
    }
    return ok();
}

Status PackageReader::read_directory(const format::Layout& layout, Array<u8>& table) noexcept {
    if (Status read = read_table(file_, layout.directory_offset, layout.directory_count,
                                 format::kEntryBytes, table);
        !read) {
        return read;
    }
    if (Status opened = open_directory(layout, table); !opened) {
        return opened;
    }
    if (Status grown = entries_.resize(layout.directory_count); !grown) {
        return grown;
    }
    for (u32 index = 0; index < layout.directory_count; ++index) {
        const u8* record = table.data() + (static_cast<usize>(index) * format::kEntryBytes);
        PackageEntry& entry = entries_[index];
        entry.id = cy::AssetId(format::read_u64(record), format::read_u64(record + 8));
        char variant[VariantKey::kCapacity + 1] = {};
        std::memcpy(variant, record + 16, VariantKey::kCapacity);
        Expected<VariantKey, Error> key = VariantKey::parse(variant);
        if (!key) {
            return make_unexpected(key.error());
        }
        entry.variant = key.value();
        std::memcpy(entry.content.bytes, record + 40, ContentHash::kByteLength);
        entry.chunk = format::read_u32(record + 72);
        entry.uncompressed_size = format::read_u64(record + 76);
        entry.dependency_first = format::read_u32(record + 84);
        entry.dependency_count = format::read_u32(record + 88);
        entry.kind = static_cast<AssetKind>(format::read_u16(record + 92));
        entry.flags = static_cast<EntryFlags>(format::read_u8(record + 94));
        if (entry.chunk != PackageEntry::kNoChunk && entry.chunk >= layout.chunk_count) {
            return fail(ErrorCode::Io, "a directory entry names a chunk the package has not got");
        }
        if (entry.dependency_first > layout.dependency_count ||
            entry.dependency_count > layout.dependency_count - entry.dependency_first) {
            return fail(ErrorCode::Io, "a directory entry's dependency slice is out of range");
        }
    }
    return ok();
}

Status PackageReader::read_frames_and_dependencies(const format::Layout& layout,
                                                   Array<u8>& table) noexcept {
    if (Status read =
            read_table(file_, layout.frame_offset, layout.frame_count, format::kFrameBytes, table);
        !read) {
        return read;
    }
    if (Status grown = frames_.resize(layout.frame_count); !grown) {
        return grown;
    }
    for (u32 index = 0; index < layout.frame_count; ++index) {
        const u8* record = table.data() + (static_cast<usize>(index) * format::kFrameBytes);
        frames_[index] = FrameIndexEntry{format::read_u64(record), format::read_u32(record + 8),
                                         format::read_u32(record + 12)};
    }

    if (Status read = read_table(file_, layout.dependency_offset, layout.dependency_count,
                                 format::kDependencyBytes, table);
        !read) {
        return read;
    }
    if (Status grown = dependencies_.resize(layout.dependency_count); !grown) {
        return grown;
    }
    for (u32 index = 0; index < layout.dependency_count; ++index) {
        const u8* record = table.data() + (static_cast<usize>(index) * format::kDependencyBytes);
        dependencies_[index] = cy::AssetId(format::read_u64(record), format::read_u64(record + 8));
    }
    return ok();
}

Expected<UniquePtr<PackageReader>, Error> PackageReader::open(
    const char* native_path, const PackageOpenOptions& options) noexcept {
    CY_ASSERT(native_path != nullptr);

    Expected<UniquePtr<PackageReader>, Error> created =
        make_unique<PackageReader>(current_allocator());
    if (!created) {
        return make_unexpected(created.error());
    }
    PackageReader& reader = *created.value();
    reader.verify_on_read_ = options.verify_on_read;

    const usize path_length = std::strlen(native_path);
    if (path_length > kMaxPathLength) {
        return fail(ErrorCode::InvalidArgument, "the package path is longer than a path may be");
    }
    std::memcpy(reader.path_, native_path, path_length);

    Expected<File, Error> file = File::open(native_path, FileMode::Read);
    if (!file) {
        return make_unexpected(file.error());
    }
    reader.file_ = std::move(file.value());

    format::Layout layout;
    if (Status read = reader.read_layout(layout); !read) {
        return make_unexpected(read.error());
    }
    reader.flags_ = static_cast<PackageFlags>(layout.flags);
    if (Status unlocked = reader.unlock(layout, options.key); !unlocked) {
        // An encrypted package opens only with its key; reading one as plaintext would be worse
        // than refusing it.
        assets_log_package_refused(native_path, unlocked.error().message);
        return make_unexpected(unlocked.error());
    }
    // Only now are the header's offsets trusted, and only as far as the file reaches: an encrypted
    // header has just been authenticated, and a plaintext one is bounds-checked like any other.
    if (!tables_fit(layout)) {
        return fail(ErrorCode::Io, "a package table extends past the end of the file");
    }

    // --- the manifest, and the compatibility gate ------------------------------------------------
    if (Status manifest = reader.read_manifest_text(layout); !manifest) {
        return make_unexpected(manifest.error());
    }
    if (Status compatible = check_compatibility(reader.manifest_.compatibility, options.runtime);
        !compatible) {
        // `core-assets-and-io` — "Incompatible package is refused": mounting fails with a
        // diagnostic rather than partially loading, and the diagnostic carries the PATH as a
        // classified field rather than as part of an event name.
        assets_log_package_refused(native_path, compatible.error().message);
        return make_unexpected(compatible.error());
    }

    // --- the tables ------------------------------------------------------------------------------
    Array<u8> table;
    if (Status chunks = reader.read_chunk_table(layout, table); !chunks) {
        return make_unexpected(chunks.error());
    }
    if (Status directory = reader.read_directory(layout, table); !directory) {
        return make_unexpected(directory.error());
    }
    if (Status rest = reader.read_frames_and_dependencies(layout, table); !rest) {
        return make_unexpected(rest.error());
    }

    // The whole file, mapped once. `map_entry` then returns a view into it for an uncompressed,
    // aligned chunk, which is the specification's memory-mapped read. A failure to map is not a
    // failure to open: every read has a copying path.
    counters::record_package_opened(false);

    if (options.map_file && memory_mapping_available()) {
        Expected<MappedFile, Error> mapping = MappedFile::map(native_path);
        if (mapping) {
            reader.mapping_ = std::move(mapping.value());
        }
    }

    return created;
}

const PackageEntry* PackageReader::find(cy::AssetId id, VariantKey variant) const noexcept {
    // The directory is sorted by (id, variant), so the entries for one id are contiguous.
    PackageEntry probe;
    probe.id = id;
    const auto* first = std::ranges::lower_bound(
        entries_, probe,
        [](const PackageEntry& a, const PackageEntry& b) noexcept { return a.id < b.id; });
    const PackageEntry* fallback = nullptr;
    for (const PackageEntry* entry = first; entry != entries_.end() && entry->id == id; ++entry) {
        if (entry->variant == variant) {
            return entry;
        }
        if (entry->variant.is_any()) {
            fallback = entry;
        }
    }
    return fallback;
}

const PackageChunk* PackageReader::find_chunk(const ContentHash& hash) const noexcept {
    const auto* found = std::ranges::lower_bound(
        chunks_, hash, [](const ContentHash& a, const ContentHash& b) noexcept { return a < b; },
        [](const PackageChunk& chunk) noexcept { return chunk.hash; });
    if (found != chunks_.end() && found->hash == hash) {
        return found;
    }
    return nullptr;
}

Span<const cy::AssetId> PackageReader::dependencies(const PackageEntry& entry) const noexcept {
    if (entry.dependency_count == 0) {
        return {};
    }
    return {dependencies_.data() + entry.dependency_first, entry.dependency_count};
}

Status PackageReader::read_chunk_payload(const PackageChunk& chunk, Array<u8>& out,
                                         u64* bytes_from_disk) const noexcept {
    out.clear();
    if (Status grown = out.resize(static_cast<usize>(chunk.uncompressed_size)); !grown) {
        return grown;
    }
    if (chunk.uncompressed_size == 0) {
        return ok();
    }
    return read_chunk_range(chunk, 0, out.data(), out.size(), bytes_from_disk, nullptr);
}

Status PackageReader::read_chunk_range(const PackageChunk& chunk, u64 offset, void* destination,
                                       usize size, u64* bytes_from_disk,
                                       u32* frames_touched) const noexcept {
    if (chunk.frame_count == 0) {
        return size == 0 ? ok()
                         : fail(ErrorCode::OutOfRange, "the chunk holds no frames to read from");
    }
    const Span<const FrameIndexEntry> index(frames_.data() + chunk.frame_first, chunk.frame_count);

    u64 read_bytes = 0;
    ChunkFrameSource source;
    source.file = &file_;
    source.mapping = mapping_.is_mapped() ? &mapping_ : nullptr;
    source.base = chunk.offset;
    source.bytes_from_disk = &read_bytes;
    source.key = payload_encrypted() ? &key_ : nullptr;
    Status done = decompress_range(chunk.method, index, chunk.frame_bytes, read_frame, &source,
                                   offset, destination, size, frames_touched);
    if (!done && source.key != nullptr && done.error().code == ErrorCode::Io) {
        ++integrity_failures_;
    }
    bytes_read_ += read_bytes;
    counters::record_package_bytes(read_bytes);
    if (bytes_from_disk != nullptr) {
        *bytes_from_disk = read_bytes;
    }
    return done;
}

Status PackageReader::read_entry(const PackageEntry& entry, Array<u8>& out,
                                 u64* bytes_from_disk) const noexcept {
    if (entry.is_deleted()) {
        return fail(ErrorCode::NotFound,
                    "the entry is a patch's deleted-entry marker and carries no payload");
    }
    if (entry.is_external() || entry.chunk == PackageEntry::kNoChunk) {
        return fail(ErrorCode::NotFound,
                    "the entry's chunk lives in another package; read it through a PackageSet");
    }
    if (Status read = read_chunk_payload(chunks_[entry.chunk], out, bytes_from_disk); !read) {
        return read;
    }
    if (verify_on_read_) {
        if (!(content_hash(out.data(), out.size()) == entry.content)) {
            ++integrity_failures_;
            counters::record_integrity_failure();
            return fail(ErrorCode::Io,
                        "the entry's payload does not match its recorded content hash");
        }
    }
    return ok();
}

Status PackageReader::read_entry_range(const PackageEntry& entry, u64 offset, void* destination,
                                       usize size, u64* bytes_from_disk,
                                       u32* frames_touched) const noexcept {
    if (entry.is_deleted() || entry.chunk == PackageEntry::kNoChunk) {
        return fail(ErrorCode::NotFound, "the entry carries no payload in this package");
    }
    return read_chunk_range(chunks_[entry.chunk], offset, destination, size, bytes_from_disk,
                            frames_touched);
}

Expected<Span<const u8>, Error> PackageReader::map_entry(const PackageEntry& entry) const noexcept {
    if (!mapping_.is_mapped()) {
        return fail(ErrorCode::Unsupported, "this package is not memory-mapped");
    }
    if (entry.chunk == PackageEntry::kNoChunk) {
        return fail(ErrorCode::NotFound, "the entry carries no payload in this package");
    }
    const PackageChunk& chunk = chunks_[entry.chunk];
    if (payload_encrypted()) {
        return fail(ErrorCode::Unsupported, "an encrypted entry cannot be mapped; it is sealed");
    }
    if (chunk.method != CompressionMethod::None) {
        return fail(ErrorCode::Unsupported, "a compressed entry cannot be mapped; decompress it");
    }
    if (!chunk.aligned) {
        return fail(ErrorCode::Unsupported,
                    "the entry was not written with chunk alignment, so it cannot be mapped");
    }
    if (chunk.offset + chunk.stored_size > mapping_.size()) {
        return fail(ErrorCode::OutOfRange, "the chunk lies past the end of the mapping");
    }
    counters::record_entry_mapped();
    return Span<const u8>(mapping_.data() + chunk.offset,
                          static_cast<usize>(chunk.uncompressed_size));
}

Status PackageReader::verify_entry(const PackageEntry& entry) const noexcept {
    Array<u8> payload;
    if (Status read = read_entry(entry, payload, nullptr); !read) {
        return read;
    }
    if (!(content_hash(payload.data(), payload.size()) == entry.content)) {
        ++integrity_failures_;
        counters::record_integrity_failure();
        return fail(ErrorCode::Io, "the entry's payload does not match its recorded content hash");
    }
    return ok();
}

const PackageChunk* PackageReader::chunk_of(const PackageEntry& entry) const noexcept {
    if (entry.chunk == PackageEntry::kNoChunk || entry.chunk >= chunks_.size()) {
        return nullptr;
    }
    return &chunks_[entry.chunk];
}

Span<const FrameIndexEntry> PackageReader::frames_of(const PackageChunk& chunk) const noexcept {
    if (chunk.frame_count == 0) {
        return {};
    }
    return {frames_.data() + chunk.frame_first, chunk.frame_count};
}

Status PackageReader::read_chunk_stored(const PackageChunk& chunk, Array<u8>& out) const noexcept {
    out.clear();
    if (Status grown = out.resize(static_cast<usize>(chunk.stored_size)); !grown) {
        return grown;
    }
    if (chunk.stored_size == 0) {
        return ok();
    }
    if (mapping_.is_mapped()) {
        if (chunk.offset + chunk.stored_size > mapping_.size()) {
            return fail(ErrorCode::OutOfRange, "the chunk lies past the end of the mapping");
        }
        std::memcpy(out.data(), mapping_.data() + chunk.offset,
                    static_cast<usize>(chunk.stored_size));
        bytes_read_ += chunk.stored_size;
        counters::record_package_bytes(chunk.stored_size);
        return ok();
    }
    Expected<usize, Error> read = file_.read_at(chunk.offset, out.data(), out.size());
    if (!read) {
        return make_unexpected(read.error());
    }
    if (read.value() != out.size()) {
        return fail(ErrorCode::Io, "the package is shorter than its chunk table claims");
    }
    bytes_read_ += chunk.stored_size;
    counters::record_package_bytes(chunk.stored_size);
    return ok();
}

Status PackageReader::decode_stored(const PackageChunk& chunk, Span<const u8> stored,
                                    void* destination) const noexcept {
    if (chunk.uncompressed_size == 0) {
        return ok();
    }
    ChunkFrameSource source;
    source.memory = stored;
    source.from_memory = true;
    source.base = chunk.offset;
    source.key = payload_encrypted() ? &key_ : nullptr;
    Status done =
        decompress_range(chunk.method, frames_of(chunk), chunk.frame_bytes, read_frame, &source, 0,
                         destination, static_cast<usize>(chunk.uncompressed_size), nullptr);
    if (!done && source.key != nullptr && done.error().code == ErrorCode::Io) {
        ++integrity_failures_;
    }
    return done;
}

Status PackageReader::read_chunk(const ContentHash& hash, Array<u8>& out) const noexcept {
    const PackageChunk* chunk = find_chunk(hash);
    if (chunk == nullptr) {
        return fail(ErrorCode::NotFound, "this package does not hold that chunk");
    }
    return read_chunk_payload(*chunk, out, nullptr);
}

// --- PackageSet
// ------------------------------------------------------------------------------------

Status PackageSet::add(PackageReader& reader, i32 priority) noexcept {
    Expected<Slot*, Error> added = packages_.emplace_back();
    if (!added) {
        return make_unexpected(added.error());
    }
    added.value()->reader = &reader;
    added.value()->priority = priority;
    added.value()->sequence = next_sequence_++;
    std::ranges::sort(packages_, [](const Slot& a, const Slot& b) noexcept {
        return a.priority != b.priority ? a.priority > b.priority : a.sequence > b.sequence;
    });
    return ok();
}

void PackageSet::clear() noexcept {
    packages_.clear();
}

PackageReader* PackageSet::holder_of(const ContentHash& hash) const noexcept {
    for (const Slot& slot : packages_) {
        if (slot.reader->find_chunk(hash) != nullptr) {
            return slot.reader;
        }
    }
    return nullptr;
}

Status PackageSet::read_chunk(const ContentHash& hash, Array<u8>& out) const noexcept {
    PackageReader* holder = holder_of(hash);
    if (holder == nullptr) {
        return fail(ErrorCode::NotFound, "no mounted package holds that chunk");
    }
    return holder->read_chunk(hash, out);
}

Status PackageSet::read_entry(const PackageReader& owner, const PackageEntry& entry,
                              Array<u8>& out) const noexcept {
    if (entry.is_deleted()) {
        return fail(ErrorCode::NotFound, "the entry is a deleted-entry marker");
    }
    if (!entry.is_external() && entry.chunk != PackageEntry::kNoChunk) {
        return owner.read_entry(entry, out, nullptr);
    }
    // The bytes are in whichever package holds the chunk — the patch shipped only the reference.
    return read_chunk(entry.content, out);
}

}  // namespace cy::assets
