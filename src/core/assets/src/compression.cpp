// The engine's compression interface, over the pinned zstd, LZ4 and libdeflate. Task 3.3.6.
//
// The only file in the engine that names any of the three codecs. Everything above it speaks
// CompressionMethod. Each codec has one compress and one decompress function below, and the public
// entry points dispatch to them; nothing else in this file knows which library is behind a method.

#include <cy/core/assets/compression.h>

#include <cy/core/assets/diagnostics.h>
#include <cy/core/base/assert.h>

#include <libdeflate.h>
#include <lz4.h>
#include <lz4hc.h>
#include <zstd.h>

#include <cstring>
#include <utility>

namespace cy::assets {
namespace {

/// zstd's level scale for the three the engine names. 1 is its fast end, 3 its default, 12 a dense
/// setting still fast enough for a cook step; the maximum, 22, costs minutes for a few percent.
int zstd_level(CompressionLevel level) noexcept {
    switch (level) {
        case CompressionLevel::Fast:
            return 1;
        case CompressionLevel::Balanced:
            return 3;
        case CompressionLevel::Dense:
            return 12;
    }
    return 3;
}

/// libdeflate's scale runs 0 to 12: 1 is its fastest compressing level, 6 zlib's default, and 12
/// its optimal parse.
int deflate_level(CompressionLevel level) noexcept {
    switch (level) {
        case CompressionLevel::Fast:
            return 1;
        case CompressionLevel::Balanced:
            return 6;
        case CompressionLevel::Dense:
            return 12;
    }
    return 6;
}

/// LZ4 takes its sizes as `int`. Anything past its own limit is refused before the cast.
bool fits_lz4(usize size) noexcept {
    return size <= static_cast<usize>(LZ4_MAX_INPUT_SIZE);
}

Expected<usize, Error> compress_zstd(CompressionLevel level, const void* input, usize input_size,
                                     void* output, usize output_capacity) noexcept {
    const usize written =
        ZSTD_compress(output, output_capacity, input, input_size, zstd_level(level));
    if (ZSTD_isError(written) != 0u) {
        // The codec's own message is not propagated: it is a third-party string, and Error carries
        // a pointer that must outlive the call. The classification is what a caller acts on.
        return fail(ErrorCode::BufferTooSmall, "the compressor refused the output buffer");
    }
    return written;
}

/// Fast and Balanced are LZ4's own block compressor; Dense is its high-compression variant at its
/// default level, which decompresses with the same function and at the same speed.
Expected<usize, Error> compress_lz4(CompressionLevel level, const void* input, usize input_size,
                                    void* output, usize output_capacity) noexcept {
    if (!fits_lz4(input_size)) {
        return fail(ErrorCode::InvalidArgument, "the payload is larger than LZ4 compresses");
    }
    const int capacity = fits_lz4(output_capacity) ? static_cast<int>(output_capacity)
                                                   : LZ4_compressBound(LZ4_MAX_INPUT_SIZE);
    const auto* source = static_cast<const char*>(input);
    auto* destination = static_cast<char*>(output);
    const int size = static_cast<int>(input_size);
    const int written =
        level == CompressionLevel::Dense
            ? LZ4_compress_HC(source, destination, size, capacity, LZ4HC_CLEVEL_DEFAULT)
            : LZ4_compress_default(source, destination, size, capacity);
    if (written <= 0 && input_size != 0) {
        return fail(ErrorCode::BufferTooSmall, "the compressor refused the output buffer");
    }
    return static_cast<usize>(written);
}

Expected<usize, Error> compress_deflate(CompressionLevel level, const void* input, usize input_size,
                                        void* output, usize output_capacity) noexcept {
    libdeflate_compressor* compressor = libdeflate_alloc_compressor(deflate_level(level));
    if (compressor == nullptr) {
        return fail(ErrorCode::OutOfMemory, "the Deflate compressor could not be allocated");
    }
    const usize written =
        libdeflate_deflate_compress(compressor, input, input_size, output, output_capacity);
    libdeflate_free_compressor(compressor);
    if (written == 0) {
        return fail(ErrorCode::BufferTooSmall, "the compressor refused the output buffer");
    }
    return written;
}

Status decompress_zstd(const void* input, usize input_size, void* output,
                       usize output_size) noexcept {
    const usize produced = ZSTD_decompress(output, output_size, input, input_size);
    if (ZSTD_isError(produced) != 0u) {
        return fail(ErrorCode::Io, "the compressed payload is malformed or truncated");
    }
    if (produced != output_size) {
        return fail(ErrorCode::Io, "the payload decompressed to a different size than recorded");
    }
    return ok();
}

Status decompress_lz4(const void* input, usize input_size, void* output,
                      usize output_size) noexcept {
    if (!fits_lz4(input_size) || !fits_lz4(output_size)) {
        return fail(ErrorCode::Io, "an LZ4 payload is larger than LZ4 decompresses");
    }
    // The SAFE decoder: it never reads past `input_size` or writes past `output_size`, whatever
    // the bytes say, which is the property a corrupt package needs from it.
    const int produced =
        LZ4_decompress_safe(static_cast<const char*>(input), static_cast<char*>(output),
                            static_cast<int>(input_size), static_cast<int>(output_size));
    if (produced < 0) {
        return fail(ErrorCode::Io, "the compressed payload is malformed or truncated");
    }
    if (std::cmp_not_equal(produced, output_size)) {
        return fail(ErrorCode::Io, "the payload decompressed to a different size than recorded");
    }
    return ok();
}

Status decompress_deflate(const void* input, usize input_size, void* output,
                          usize output_size) noexcept {
    libdeflate_decompressor* decompressor = libdeflate_alloc_decompressor();
    if (decompressor == nullptr) {
        return fail(ErrorCode::OutOfMemory, "the Deflate decompressor could not be allocated");
    }
    usize produced = 0;
    const libdeflate_result result = libdeflate_deflate_decompress(decompressor, input, input_size,
                                                                   output, output_size, &produced);
    libdeflate_free_decompressor(decompressor);
    if (result != LIBDEFLATE_SUCCESS) {
        return fail(ErrorCode::Io, "the compressed payload is malformed or truncated");
    }
    if (produced != output_size) {
        return fail(ErrorCode::Io, "the payload decompressed to a different size than recorded");
    }
    return ok();
}

Status copy_stored(const void* input, usize input_size, void* output, usize output_size) noexcept {
    if (input_size != output_size) {
        return fail(ErrorCode::Io, "a stored payload's size does not match its recorded size");
    }
    if (output_size != 0) {
        std::memcpy(output, input, output_size);
    }
    return ok();
}

}  // namespace

const char* compression_method_name(CompressionMethod method) noexcept {
    switch (method) {
        case CompressionMethod::None:
            return "none";
        case CompressionMethod::Zstd:
            return "zstd";
        case CompressionMethod::Lz4:
            return "lz4";
        case CompressionMethod::Deflate:
            return "deflate";
    }
    return "unknown";
}

bool compression_method_available(CompressionMethod method) noexcept {
    switch (method) {
        case CompressionMethod::None:
        case CompressionMethod::Zstd:
        case CompressionMethod::Lz4:
        case CompressionMethod::Deflate:
            return true;
    }
    return false;
}

usize compress_bound(CompressionMethod method, usize input_size) noexcept {
    switch (method) {
        case CompressionMethod::None:
            return input_size;
        case CompressionMethod::Zstd:
            return ZSTD_compressBound(input_size);
        case CompressionMethod::Lz4:
            return fits_lz4(input_size)
                       ? static_cast<usize>(LZ4_compressBound(static_cast<int>(input_size)))
                       : 0;
        case CompressionMethod::Deflate:
            return libdeflate_deflate_compress_bound(nullptr, input_size);
    }
    return 0;
}

Expected<usize, Error> compress(CompressionMethod method, CompressionLevel level, const void* input,
                                usize input_size, void* output, usize output_capacity) noexcept {
    if (!compression_method_available(method)) {
        return fail(ErrorCode::InvalidArgument, "unknown compression method");
    }
    if (input_size != 0 && input == nullptr) {
        return fail(ErrorCode::InvalidArgument, "compress was given a null input of non-zero size");
    }

    Expected<usize, Error> written = usize{0};
    switch (method) {
        case CompressionMethod::None:
            if (output_capacity < input_size) {
                return fail(ErrorCode::BufferTooSmall,
                            "the stored-method output buffer is too small");
            }
            if (input_size != 0) {
                std::memcpy(output, input, input_size);
            }
            return input_size;
        case CompressionMethod::Zstd:
            written = compress_zstd(level, input, input_size, output, output_capacity);
            break;
        case CompressionMethod::Lz4:
            written = compress_lz4(level, input, input_size, output, output_capacity);
            break;
        case CompressionMethod::Deflate:
            written = compress_deflate(level, input, input_size, output, output_capacity);
            break;
    }
    counters::record_compression(input_size, written ? written.value() : 0);
    return written;
}

Status decompress(CompressionMethod method, const void* input, usize input_size, void* output,
                  usize output_size) noexcept {
    switch (method) {
        case CompressionMethod::None:
            return copy_stored(input, input_size, output, output_size);
        case CompressionMethod::Zstd:
            return decompress_zstd(input, input_size, output, output_size);
        case CompressionMethod::Lz4:
            return decompress_lz4(input, input_size, output, output_size);
        case CompressionMethod::Deflate:
            return decompress_deflate(input, input_size, output, output_size);
    }
    return fail(ErrorCode::InvalidArgument, "unknown compression method");
}

Status compress_framed(CompressionMethod method, CompressionLevel level, const void* input,
                       usize input_size, u32 frame_bytes, Array<u8>& output,
                       Array<FrameIndexEntry>& index) noexcept {
    if (!compression_method_available(method)) {
        return fail(ErrorCode::InvalidArgument, "unknown compression method");
    }
    if (frame_bytes == 0) {
        return fail(ErrorCode::InvalidArgument, "a frame of zero bytes would never terminate");
    }

    output.clear();
    index.clear();

    const auto* cursor = static_cast<const u8*>(input);
    usize remaining = input_size;
    u64 compressed_offset = 0;

    while (remaining != 0) {
        const u32 span = remaining < frame_bytes ? static_cast<u32>(remaining) : frame_bytes;
        const usize bound = compress_bound(method, span);
        const usize base = output.size();
        if (Status grown = output.resize(base + bound); !grown) {
            return grown;
        }

        Expected<usize, Error> written =
            compress(method, level, cursor, span, output.data() + base, bound);
        if (!written) {
            return make_unexpected(written.error());
        }
        // A frame that compressed larger than it started is stored: the reader is told which by the
        // frame's own compressed size matching its uncompressed size, so no per-frame flag is
        // needed and a pathological payload never grows the package.
        usize frame_size = written.value();
        if (frame_size >= span) {
            std::memcpy(output.data() + base, cursor, span);
            frame_size = span;
        }
        if (Status shrunk = output.resize(base + frame_size); !shrunk) {
            return shrunk;
        }

        if (Status added = index.push_back(
                FrameIndexEntry{compressed_offset, static_cast<u32>(frame_size), span});
            !added) {
            return added;
        }

        compressed_offset += frame_size;
        cursor += span;
        remaining -= span;
    }
    return ok();
}

Status decompress_range(CompressionMethod method, Span<const FrameIndexEntry> index,
                        u32 frame_bytes, FrameReader reader, void* reader_user, u64 offset,
                        void* destination, usize size, u32* frames_touched) noexcept {
    if (frames_touched != nullptr) {
        *frames_touched = 0;
    }
    if (!compression_method_available(method)) {
        return fail(ErrorCode::InvalidArgument, "unknown compression method");
    }
    if (reader == nullptr) {
        return fail(ErrorCode::InvalidArgument, "decompress_range needs a frame reader");
    }
    if (frame_bytes == 0) {
        return fail(ErrorCode::InvalidArgument,
                    "a frame index with a zero frame size is malformed");
    }
    if (size == 0) {
        return ok();
    }
    const u64 total = framed_uncompressed_size(index);
    if (offset > total || size > total - offset) {
        return fail(ErrorCode::OutOfRange, "the requested range lies outside the payload");
    }

    // Only the frames covering the range. The first and last are decompressed whole and clipped;
    // everything before and after is never read.
    const auto first = static_cast<usize>(offset / frame_bytes);
    const auto last = static_cast<usize>((offset + size - 1) / frame_bytes);
    CY_ASSERT_MSG(last < index.size(), "the frame index is shorter than the size it describes");

    // One scratch frame, reused. `frame_bytes` bounds both the compressed read and the
    // decompressed result, because a frame that grew was stored instead (see compress_framed).
    Array<u8> compressed;
    Array<u8> plain;
    if (Status grown = compressed.resize(frame_bytes); !grown) {
        return grown;
    }
    if (Status grown = plain.resize(frame_bytes); !grown) {
        return grown;
    }

    auto* out = static_cast<u8*>(destination);
    usize produced = 0;
    for (usize frame = first; frame <= last; ++frame) {
        const FrameIndexEntry& entry = index[frame];
        if (entry.compressed_size > frame_bytes || entry.uncompressed_size > frame_bytes) {
            return fail(ErrorCode::Io, "a frame index entry is larger than the frame size");
        }
        if (Status read = reader(reader_user, entry.compressed_offset, compressed.data(),
                                 entry.compressed_size);
            !read) {
            return read;
        }

        const u8* frame_plain = nullptr;
        if (entry.compressed_size == entry.uncompressed_size) {
            frame_plain = compressed.data();  // stored, either by method or by growth
        } else {
            if (Status expanded = decompress(method, compressed.data(), entry.compressed_size,
                                             plain.data(), entry.uncompressed_size);
                !expanded) {
                return expanded;
            }
            frame_plain = plain.data();
        }

        const u64 frame_start = static_cast<u64>(frame) * frame_bytes;
        const u64 clip_start = offset > frame_start ? offset - frame_start : 0;
        const u64 frame_end = frame_start + entry.uncompressed_size;
        const u64 wanted_end = offset + size;
        const u64 clip_end = (wanted_end < frame_end ? wanted_end : frame_end) - frame_start;
        const auto span = static_cast<usize>(clip_end - clip_start);
        std::memcpy(out + produced, frame_plain + clip_start, span);
        produced += span;
        counters::record_decompression(span, 1);

        if (frames_touched != nullptr) {
            ++*frames_touched;
        }
    }

    if (produced != size) {
        return fail(ErrorCode::Io, "the frame index does not cover the requested range");
    }
    return ok();
}

u64 framed_uncompressed_size(Span<const FrameIndexEntry> index) noexcept {
    u64 total = 0;
    for (const FrameIndexEntry& entry : index) {
        total += entry.uncompressed_size;
    }
    return total;
}

CompressionMethod default_method_for(PayloadForm form) noexcept {
    return form == PayloadForm::AlreadyCompressed ? CompressionMethod::None
                                                  : CompressionMethod::Zstd;
}

}  // namespace cy::assets
