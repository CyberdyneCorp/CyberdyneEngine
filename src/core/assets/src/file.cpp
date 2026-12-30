// Native file and directory access. Task 3.3.5.
//
// PORTABILITY. Directory operations go through std::filesystem's std::error_code overloads, which
// are portable and do not throw. The two things std::filesystem does not offer — positional reads
// and memory mapping — are POSIX here, behind CY_ASSETS_POSIX_IO. design.md section 9 asks for no
// new platform-conditional code without a stated reason; the reason is that there is no portable
// spelling of either, and the conditional is confined to this file with the non-POSIX branch
// returning Unsupported rather than silently doing something else. The Windows implementation is
// CreateFileMapping/MapViewOfFile and ReadFile with an OVERLAPPED offset; it is NOT written here,
// because it cannot be compiled or tested on this machine and prose that has never run is worse
// than an honest refusal.

#include <cy/core/assets/file.h>

#include <cy/core/base/assert.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#if defined(__unix__) || defined(__APPLE__)
#    define CY_ASSETS_POSIX_IO 1
#    define CY_ASSETS_WIN32_IO 0
#    include <fcntl.h>
#    include <sys/mman.h>
#    include <sys/stat.h>
#    include <unistd.h>
#elif defined(_WIN32)
#    define CY_ASSETS_POSIX_IO 0
#    define CY_ASSETS_WIN32_IO 1
#    include <fcntl.h>
#    include <io.h>
#    include <sys/stat.h>
#    define NOMINMAX
#    define WIN32_LEAN_AND_MEAN
#    include <windows.h>
#else
#    define CY_ASSETS_POSIX_IO 0
#    define CY_ASSETS_WIN32_IO 0
#endif

namespace cy::assets {
namespace {

namespace stdfs = std::filesystem;

/// One place the platform's own number becomes an Error, so every call reports it the same way.
Error from_errno(ErrorCode code, const char* message) noexcept {
    return Error{code, message, static_cast<i64>(errno)};
}

/// Map an std::error_code onto the engine's classification. The value travels in `system_code`, so
/// nothing is lost by the classification being coarse.
Error from_error_code(const std::error_code& code, const char* message) noexcept {
    ErrorCode classification = ErrorCode::Io;
    if (code == std::errc::no_such_file_or_directory) {
        classification = ErrorCode::NotFound;
    } else if (code == std::errc::permission_denied) {
        classification = ErrorCode::PermissionDenied;
    } else if (code == std::errc::file_exists) {
        classification = ErrorCode::AlreadyExists;
    }
    return Error{classification, message, static_cast<i64>(code.value())};
}

#if CY_ASSETS_POSIX_IO
int posix_flags(FileMode mode) noexcept {
    switch (mode) {
        case FileMode::Read:
            return O_RDONLY;
        case FileMode::Write:
            return O_WRONLY | O_CREAT | O_TRUNC;
        case FileMode::Append:
            return O_WRONLY | O_CREAT | O_APPEND;
        case FileMode::ReadWrite:
            return O_RDWR;
    }
    return O_RDONLY;
}
#elif CY_ASSETS_WIN32_IO
// MSVC's `<io.h>` provides POSIX-shaped file descriptors with `_open`, `_read`, `_write`,
// `_lseeki64`, `_close`, and `_commit` (the `fsync` analogue). Using them keeps `File::handle_` an
// `int` on every platform and lets the class members stay the same shape without a `void*` cast.
int win32_flags(FileMode mode) noexcept {
    switch (mode) {
        case FileMode::Read:
            return _O_RDONLY | _O_BINARY;
        case FileMode::Write:
            return _O_WRONLY | _O_CREAT | _O_TRUNC | _O_BINARY;
        case FileMode::Append:
            return _O_WRONLY | _O_CREAT | _O_APPEND | _O_BINARY;
        case FileMode::ReadWrite:
            return _O_RDWR | _O_BINARY;
    }
    return _O_RDONLY | _O_BINARY;
}

/// ReadFile at `offset` until `size` bytes or the end of the file, whichever comes first.
Expected<usize, Error> read_at_overlapped(HANDLE native, u64 offset, void* destination,
                                          usize size) noexcept {
    auto* cursor = static_cast<u8*>(destination);
    usize total = 0;
    while (total < size) {
        const u64 at = offset + total;
        OVERLAPPED overlapped = {};
        overlapped.Offset = static_cast<DWORD>(at & 0xFFFFFFFFULL);
        overlapped.OffsetHigh = static_cast<DWORD>((at >> 32) & 0xFFFFFFFFULL);
        const DWORD chunk = static_cast<DWORD>(std::min<usize>(size - total, 0x40000000U));
        DWORD got = 0;
        if (!::ReadFile(native, cursor + total, chunk, &got, &overlapped)) {
            if (::GetLastError() == ERROR_HANDLE_EOF) {
                break;
            }
            errno = EIO;
            return make_unexpected(from_errno(ErrorCode::Io, "the file could not be read"));
        }
        if (got == 0) {
            break;
        }
        total += static_cast<usize>(got);
    }
    return total;
}
#endif

/// A counter that makes two concurrent atomic writes to one path pick different temporaries.
/// Combined with the process id so that two processes do not collide either.
u64 next_temporary_serial() noexcept {
    static std::atomic<u64> serial{0};
    return serial.fetch_add(1, std::memory_order_relaxed);
}

}  // namespace

// --- File --------------------------------------------------------------------------------------
//
// READ, WRITE, SEEK AND FLUSH ARE NOT CONST, and clang-tidy's `readability-make-member-function-
// const` is right about the language and wrong about the meaning. None of them writes a member: the
// state they change is the KERNEL'S — the file position, the page cache, the bytes on the device —
// reached through a descriptor this object happens to hold by value. Marking them const would say
// "calling this twice from two threads is fine", which is exactly what a shared file position makes
// false. The NOLINTs below carry that reason rather than repeating it at each one.

File::~File() {
    close();
}

File::File(File&& other) noexcept : handle_(other.handle_) {
    other.handle_ = -1;
}

File& File::operator=(File&& other) noexcept {
    if (this != &other) {
        close();
        handle_ = other.handle_;
        other.handle_ = -1;
    }
    return *this;
}

Expected<File, Error> File::open(const char* path, FileMode mode) noexcept {
#if CY_ASSETS_POSIX_IO
    CY_ASSERT(path != nullptr);
    const int handle = ::open(path, posix_flags(mode), 0644);
    if (handle < 0) {
        const ErrorCode code = errno == ENOENT   ? ErrorCode::NotFound
                               : errno == EACCES ? ErrorCode::PermissionDenied
                                                 : ErrorCode::Io;
        return make_unexpected(from_errno(code, "the file could not be opened"));
    }
    File file;
    file.handle_ = handle;
    return file;
#elif CY_ASSETS_WIN32_IO
    CY_ASSERT(path != nullptr);
    int handle = -1;
    // _sopen_s with _SH_DENYNO — same shape as ::open with default share access. _S_IREAD |
    // _S_IWRITE is the umask analogue for newly-created files.
    const errno_t err =
        ::_sopen_s(&handle, path, win32_flags(mode), _SH_DENYNO, _S_IREAD | _S_IWRITE);
    if (err != 0 || handle < 0) {
        errno = err;
        const ErrorCode code = err == ENOENT   ? ErrorCode::NotFound
                               : err == EACCES ? ErrorCode::PermissionDenied
                                               : ErrorCode::Io;
        return make_unexpected(from_errno(code, "the file could not be opened"));
    }
    File file;
    file.handle_ = handle;
    return file;
#else
    (void)path;
    (void)mode;
    return fail(ErrorCode::Unsupported, "file access is not implemented for this platform");
#endif
}

// NOLINTNEXTLINE(readability-make-member-function-const): see the note above.
Expected<usize, Error> File::read(void* destination, usize size) noexcept {
#if CY_ASSETS_POSIX_IO
    if (handle_ < 0) {
        return fail(ErrorCode::InvalidArgument, "read on a file that is not open");
    }
    auto* cursor = static_cast<u8*>(destination);
    usize total = 0;
    while (total < size) {
        const ::ssize_t got = ::read(handle_, cursor + total, size - total);
        if (got < 0) {
            if (errno == EINTR) {
                continue;
            }
            return make_unexpected(from_errno(ErrorCode::Io, "the file could not be read"));
        }
        if (got == 0) {
            break;  // end of file: a short read, not a failure
        }
        total += static_cast<usize>(got);
    }
    return total;
#elif CY_ASSETS_WIN32_IO
    if (handle_ < 0) {
        return fail(ErrorCode::InvalidArgument, "read on a file that is not open");
    }
    auto* cursor = static_cast<u8*>(destination);
    usize total = 0;
    while (total < size) {
        // _read takes an unsigned int for the size — clamp per call to avoid overflow on
        // multi-gigabyte reads. Same short-read semantics as POSIX.
        const unsigned int chunk =
            static_cast<unsigned int>(std::min<usize>(size - total, 0x40000000U));
        const int got = ::_read(handle_, cursor + total, chunk);
        if (got < 0) {
            return make_unexpected(from_errno(ErrorCode::Io, "the file could not be read"));
        }
        if (got == 0) {
            break;
        }
        total += static_cast<usize>(got);
    }
    return total;
#else
    (void)destination;
    (void)size;
    return fail(ErrorCode::Unsupported, "file access is not implemented for this platform");
#endif
}

// NOLINTNEXTLINE(readability-make-member-function-const): see the note above.
Expected<usize, Error> File::read_at(u64 offset, void* destination, usize size) noexcept {
#if CY_ASSETS_POSIX_IO
    if (handle_ < 0) {
        return fail(ErrorCode::InvalidArgument, "read_at on a file that is not open");
    }
    auto* cursor = static_cast<u8*>(destination);
    usize total = 0;
    while (total < size) {
        const ::ssize_t got =
            ::pread(handle_, cursor + total, size - total, static_cast<::off_t>(offset + total));
        if (got < 0) {
            if (errno == EINTR) {
                continue;
            }
            return make_unexpected(from_errno(ErrorCode::Io, "the file could not be read"));
        }
        if (got == 0) {
            break;
        }
        total += static_cast<usize>(got);
    }
    return total;
#elif CY_ASSETS_WIN32_IO
    if (handle_ < 0) {
        return fail(ErrorCode::InvalidArgument, "read_at on a file that is not open");
    }
    // MSVC has no pread; use ReadFile with an OVERLAPPED offset via the underlying HANDLE. Each
    // call names its own offset, so concurrent read_ats on the same file do not race each other.
    //
    // THE CURSOR IS PUT BACK BY HAND. On a handle opened without FILE_FLAG_OVERLAPPED — which is
    // every handle `_open` returns — ReadFile still reads at the OVERLAPPED offset but then leaves
    // the file pointer after what it read, so a read_at would move the cursor that `read` and
    // `tell` see. pread's contract, and this function's, is that it does not.
    const HANDLE native = reinterpret_cast<HANDLE>(::_get_osfhandle(handle_));
    if (native == INVALID_HANDLE_VALUE) {
        return make_unexpected(from_errno(ErrorCode::Io, "the file handle is invalid"));
    }
    const __int64 kept_position = ::_lseeki64(handle_, 0, SEEK_CUR);
    if (kept_position < 0) {
        return make_unexpected(from_errno(ErrorCode::Io, "the file position could not be read"));
    }
    const Expected<usize, Error> read = read_at_overlapped(native, offset, destination, size);
    if (::_lseeki64(handle_, kept_position, SEEK_SET) != kept_position) {
        return make_unexpected(from_errno(ErrorCode::Io, "the file position could not be kept"));
    }
    return read;
#else
    (void)offset;
    (void)destination;
    (void)size;
    return fail(ErrorCode::Unsupported, "file access is not implemented for this platform");
#endif
}

// NOLINTNEXTLINE(readability-make-member-function-const): see the note above.
Status File::write(const void* source, usize size) noexcept {
#if CY_ASSETS_POSIX_IO
    if (handle_ < 0) {
        return fail(ErrorCode::InvalidArgument, "write on a file that is not open");
    }
    const auto* cursor = static_cast<const u8*>(source);
    usize total = 0;
    while (total < size) {
        const ::ssize_t put = ::write(handle_, cursor + total, size - total);
        if (put < 0) {
            if (errno == EINTR) {
                continue;
            }
            return make_unexpected(from_errno(ErrorCode::Io, "the file could not be written"));
        }
        total += static_cast<usize>(put);
    }
    return ok();
#elif CY_ASSETS_WIN32_IO
    if (handle_ < 0) {
        return fail(ErrorCode::InvalidArgument, "write on a file that is not open");
    }
    const auto* cursor = static_cast<const u8*>(source);
    usize total = 0;
    while (total < size) {
        const unsigned int chunk =
            static_cast<unsigned int>(std::min<usize>(size - total, 0x40000000U));
        const int put = ::_write(handle_, cursor + total, chunk);
        if (put < 0) {
            return make_unexpected(from_errno(ErrorCode::Io, "the file could not be written"));
        }
        total += static_cast<usize>(put);
    }
    return ok();
#else
    (void)source;
    (void)size;
    return fail(ErrorCode::Unsupported, "file access is not implemented for this platform");
#endif
}

// NOLINTNEXTLINE(readability-make-member-function-const): see the note above.
Expected<u64, Error> File::seek(i64 offset, SeekOrigin origin) noexcept {
#if CY_ASSETS_POSIX_IO
    if (handle_ < 0) {
        return fail(ErrorCode::InvalidArgument, "seek on a file that is not open");
    }
    int whence = SEEK_END;
    if (origin == SeekOrigin::Begin) {
        whence = SEEK_SET;
    } else if (origin == SeekOrigin::Current) {
        whence = SEEK_CUR;
    }
    const ::off_t position = ::lseek(handle_, static_cast<::off_t>(offset), whence);
    if (position < 0) {
        return make_unexpected(from_errno(ErrorCode::Io, "the file could not be sought"));
    }
    return static_cast<u64>(position);
#elif CY_ASSETS_WIN32_IO
    if (handle_ < 0) {
        return fail(ErrorCode::InvalidArgument, "seek on a file that is not open");
    }
    int whence = SEEK_END;
    if (origin == SeekOrigin::Begin) {
        whence = SEEK_SET;
    } else if (origin == SeekOrigin::Current) {
        whence = SEEK_CUR;
    }
    const __int64 position = ::_lseeki64(handle_, offset, whence);
    if (position < 0) {
        return make_unexpected(from_errno(ErrorCode::Io, "the file could not be sought"));
    }
    return static_cast<u64>(position);
#else
    (void)offset;
    (void)origin;
    return fail(ErrorCode::Unsupported, "file access is not implemented for this platform");
#endif
}

Expected<u64, Error> File::tell() const noexcept {
#if CY_ASSETS_POSIX_IO
    if (handle_ < 0) {
        return fail(ErrorCode::InvalidArgument, "tell on a file that is not open");
    }
    const ::off_t position = ::lseek(handle_, 0, SEEK_CUR);
    if (position < 0) {
        return make_unexpected(from_errno(ErrorCode::Io, "the file position could not be read"));
    }
    return static_cast<u64>(position);
#elif CY_ASSETS_WIN32_IO
    if (handle_ < 0) {
        return fail(ErrorCode::InvalidArgument, "tell on a file that is not open");
    }
    const __int64 position = ::_lseeki64(handle_, 0, SEEK_CUR);
    if (position < 0) {
        return make_unexpected(from_errno(ErrorCode::Io, "the file position could not be read"));
    }
    return static_cast<u64>(position);
#else
    return fail(ErrorCode::Unsupported, "file access is not implemented for this platform");
#endif
}

Expected<u64, Error> File::size() const noexcept {
#if CY_ASSETS_POSIX_IO
    if (handle_ < 0) {
        return fail(ErrorCode::InvalidArgument, "size on a file that is not open");
    }
    struct ::stat information = {};
    if (::fstat(handle_, &information) != 0) {
        return make_unexpected(from_errno(ErrorCode::Io, "the file size could not be read"));
    }
    return static_cast<u64>(information.st_size);
#elif CY_ASSETS_WIN32_IO
    if (handle_ < 0) {
        return fail(ErrorCode::InvalidArgument, "size on a file that is not open");
    }
    struct ::_stat64 information = {};
    if (::_fstat64(handle_, &information) != 0) {
        return make_unexpected(from_errno(ErrorCode::Io, "the file size could not be read"));
    }
    return static_cast<u64>(information.st_size);
#else
    return fail(ErrorCode::Unsupported, "file access is not implemented for this platform");
#endif
}

// NOLINTNEXTLINE(readability-make-member-function-const): see the note above.
Status File::flush() noexcept {
#if CY_ASSETS_POSIX_IO
    if (handle_ < 0) {
        return fail(ErrorCode::InvalidArgument, "flush on a file that is not open");
    }
    if (::fsync(handle_) != 0) {
        // EINVAL on a filesystem or a device that cannot sync — a pipe, or some tmpfs mounts. The
        // data is already where it is going, so this is not an error the caller can act on.
        if (errno != EINVAL) {
            return make_unexpected(from_errno(ErrorCode::Io, "the file could not be flushed"));
        }
    }
    return ok();
#elif CY_ASSETS_WIN32_IO
    if (handle_ < 0) {
        return fail(ErrorCode::InvalidArgument, "flush on a file that is not open");
    }
    if (::_commit(handle_) != 0) {
        // EINVAL on a handle whose underlying object does not support flushing — pipes, sockets.
        // Same rationale as POSIX above: the data is already where it is going.
        if (errno != EINVAL) {
            return make_unexpected(from_errno(ErrorCode::Io, "the file could not be flushed"));
        }
    }
    return ok();
#else
    return fail(ErrorCode::Unsupported, "file access is not implemented for this platform");
#endif
}

void File::close() noexcept {
#if CY_ASSETS_POSIX_IO
    if (handle_ >= 0) {
        (void)::close(handle_);
        handle_ = -1;
    }
#elif CY_ASSETS_WIN32_IO
    if (handle_ >= 0) {
        (void)::_close(handle_);
        handle_ = -1;
    }
#endif
}

// --- MappedFile --------------------------------------------------------------------------------

MappedFile::~MappedFile() {
    unmap();
}

MappedFile::MappedFile(MappedFile&& other) noexcept
    : data_(other.data_), size_(other.size_), base_(other.base_), base_size_(other.base_size_) {
    other.data_ = nullptr;
    other.size_ = 0;
    other.base_ = nullptr;
    other.base_size_ = 0;
}

MappedFile& MappedFile::operator=(MappedFile&& other) noexcept {
    if (this != &other) {
        unmap();
        data_ = other.data_;
        size_ = other.size_;
        base_ = other.base_;
        base_size_ = other.base_size_;
        other.data_ = nullptr;
        other.size_ = 0;
        other.base_ = nullptr;
        other.base_size_ = 0;
    }
    return *this;
}

Expected<MappedFile, Error> MappedFile::map(const char* path, u64 offset, usize length) noexcept {
#if CY_ASSETS_POSIX_IO
    CY_ASSERT(path != nullptr);
    const int handle = ::open(path, O_RDONLY);
    if (handle < 0) {
        const ErrorCode code = errno == ENOENT ? ErrorCode::NotFound : ErrorCode::Io;
        return make_unexpected(from_errno(code, "the file could not be opened for mapping"));
    }

    struct ::stat information = {};
    if (::fstat(handle, &information) != 0) {
        (void)::close(handle);
        return make_unexpected(from_errno(ErrorCode::Io, "the file size could not be read"));
    }
    const u64 total = static_cast<u64>(information.st_size);
    if (offset > total) {
        (void)::close(handle);
        return fail(ErrorCode::OutOfRange, "the mapping offset is past the end of the file");
    }
    const auto span = length == 0 ? static_cast<usize>(total - offset) : length;
    if (span == 0) {
        (void)::close(handle);
        return fail(ErrorCode::InvalidArgument, "an empty range cannot be mapped");
    }
    if (offset + span > total) {
        (void)::close(handle);
        return fail(ErrorCode::OutOfRange, "the mapping extends past the end of the file");
    }

    // mmap requires a page-aligned offset, so the mapping starts at the page below and `data_`
    // points into it. A caller therefore never has to align its own offsets.
    const usize granularity = memory_mapping_granularity();
    const u64 aligned = offset - (offset % granularity);
    const auto slack = static_cast<usize>(offset - aligned);
    const usize base_span = span + slack;

    void* mapping =
        ::mmap(nullptr, base_span, PROT_READ, MAP_PRIVATE, handle, static_cast<::off_t>(aligned));
    // The descriptor is closed immediately: the mapping holds its own reference to the file, which
    // is what keeps a mapped package independent of the process's descriptor budget.
    (void)::close(handle);
    if (mapping == MAP_FAILED) {
        return make_unexpected(from_errno(ErrorCode::Io, "the file could not be mapped"));
    }

    MappedFile mapped;
    mapped.base_ = mapping;
    mapped.base_size_ = base_span;
    mapped.data_ = static_cast<const u8*>(mapping) + slack;
    mapped.size_ = span;
    return mapped;
#elif CY_ASSETS_WIN32_IO
    CY_ASSERT(path != nullptr);
    // Windows requires two handles: one for the file, one for the mapping object. The file handle
    // is closed once the mapping is created — the mapping keeps its own reference, just like the
    // POSIX branch closes the descriptor.
    const HANDLE file_handle = ::CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr,
                                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file_handle == INVALID_HANDLE_VALUE) {
        const DWORD gle = ::GetLastError();
        const ErrorCode code = gle == ERROR_FILE_NOT_FOUND || gle == ERROR_PATH_NOT_FOUND
                                   ? ErrorCode::NotFound
                                   : ErrorCode::Io;
        errno = gle == ERROR_FILE_NOT_FOUND ? ENOENT : EIO;
        return make_unexpected(from_errno(code, "the file could not be opened for mapping"));
    }
    LARGE_INTEGER total_li{};
    if (!::GetFileSizeEx(file_handle, &total_li)) {
        ::CloseHandle(file_handle);
        errno = EIO;
        return make_unexpected(from_errno(ErrorCode::Io, "the file size could not be read"));
    }
    const u64 total = static_cast<u64>(total_li.QuadPart);
    if (offset > total) {
        ::CloseHandle(file_handle);
        return fail(ErrorCode::OutOfRange, "the mapping offset is past the end of the file");
    }
    const auto span = length == 0 ? static_cast<usize>(total - offset) : length;
    if (span == 0) {
        ::CloseHandle(file_handle);
        return fail(ErrorCode::InvalidArgument, "an empty range cannot be mapped");
    }
    if (offset + span > total) {
        ::CloseHandle(file_handle);
        return fail(ErrorCode::OutOfRange, "the mapping extends past the end of the file");
    }
    // MapViewOfFile requires the offset to be a multiple of the allocation granularity, so the
    // mapping starts at the boundary below and `data_` points into it. Same shape as the POSIX
    // path above.
    const usize granularity = memory_mapping_granularity();
    const u64 aligned = offset - (offset % granularity);
    const auto slack = static_cast<usize>(offset - aligned);
    const usize base_span = span + slack;
    const HANDLE mapping_handle = ::CreateFileMappingA(
        file_handle, nullptr, PAGE_READONLY, static_cast<DWORD>((offset + span) >> 32),
        static_cast<DWORD>((offset + span) & 0xFFFFFFFFULL), nullptr);
    ::CloseHandle(file_handle);
    if (mapping_handle == nullptr) {
        errno = EIO;
        return make_unexpected(from_errno(ErrorCode::Io, "the file could not be mapped"));
    }
    void* view = ::MapViewOfFile(mapping_handle, FILE_MAP_READ, static_cast<DWORD>(aligned >> 32),
                                 static_cast<DWORD>(aligned & 0xFFFFFFFFULL), base_span);
    // Close the mapping handle: the view holds its own reference, and closing the handle here
    // keeps the shape symmetric with the POSIX branch that closes the fd.
    ::CloseHandle(mapping_handle);
    if (view == nullptr) {
        errno = EIO;
        return make_unexpected(from_errno(ErrorCode::Io, "the file could not be mapped"));
    }
    MappedFile mapped;
    mapped.base_ = view;
    mapped.base_size_ = base_span;
    mapped.data_ = static_cast<const u8*>(view) + slack;
    mapped.size_ = span;
    return mapped;
#else
    (void)path;
    (void)offset;
    (void)length;
    return fail(ErrorCode::Unsupported, "memory mapping is not implemented for this platform");
#endif
}

void MappedFile::unmap() noexcept {
#if CY_ASSETS_POSIX_IO
    if (base_ != nullptr) {
        (void)::munmap(base_, base_size_);
    }
#elif CY_ASSETS_WIN32_IO
    if (base_ != nullptr) {
        (void)::UnmapViewOfFile(base_);
    }
#endif
    base_ = nullptr;
    base_size_ = 0;
    data_ = nullptr;
    size_ = 0;
}

bool memory_mapping_available() noexcept {
    return CY_ASSETS_POSIX_IO != 0 || CY_ASSETS_WIN32_IO != 0;
}

usize memory_mapping_granularity() noexcept {
#if CY_ASSETS_POSIX_IO
    const long page = ::sysconf(_SC_PAGESIZE);
    return page > 0 ? static_cast<usize>(page) : usize{4096};
#elif CY_ASSETS_WIN32_IO
    SYSTEM_INFO info = {};
    ::GetSystemInfo(&info);
    // MapViewOfFile aligns to dwAllocationGranularity (typically 64 KiB), NOT dwPageSize. That is
    // what a caller must round to, so return the allocation granularity here.
    return info.dwAllocationGranularity > 0 ? static_cast<usize>(info.dwAllocationGranularity)
                                            : usize{65536};
#else
    return 4096;
#endif
}

// --- Directories -------------------------------------------------------------------------------

namespace fs {

bool exists(const char* path) noexcept {
    std::error_code code;
    return stdfs::exists(stdfs::path(path), code) && !code;
}

bool is_directory(const char* path) noexcept {
    std::error_code code;
    return stdfs::is_directory(stdfs::path(path), code) && !code;
}

Expected<u64, Error> file_size(const char* path) noexcept {
    std::error_code code;
    const std::uintmax_t size = stdfs::file_size(stdfs::path(path), code);
    if (code) {
        return make_unexpected(from_error_code(code, "the file size could not be read"));
    }
    return static_cast<u64>(size);
}

Status create_directories(const char* path) noexcept {
    std::error_code code;
    stdfs::create_directories(stdfs::path(path), code);
    if (code) {
        return make_unexpected(from_error_code(code, "the directory could not be created"));
    }
    return ok();
}

Status remove_file(const char* path) noexcept {
    std::error_code code;
    if (!stdfs::remove(stdfs::path(path), code)) {
        if (code) {
            return make_unexpected(from_error_code(code, "the file could not be removed"));
        }
        return fail(ErrorCode::NotFound, "there is no such file");
    }
    return ok();
}

Status remove_directory_recursive(const char* path) noexcept {
    std::error_code code;
    stdfs::remove_all(stdfs::path(path), code);
    if (code) {
        return make_unexpected(from_error_code(code, "the directory could not be removed"));
    }
    return ok();
}

Status move_file(const char* from, const char* to) noexcept {
    std::error_code code;
    stdfs::rename(stdfs::path(from), stdfs::path(to), code);
    if (code) {
        return make_unexpected(from_error_code(code, "the file could not be moved"));
    }
    return ok();
}

Status copy_file(const char* from, const char* to) noexcept {
    std::error_code code;
    stdfs::copy_file(stdfs::path(from), stdfs::path(to), stdfs::copy_options::overwrite_existing,
                     code);
    if (code) {
        return make_unexpected(from_error_code(code, "the file could not be copied"));
    }
    return ok();
}

Status enumerate(const char* path, bool recursive, DirectoryVisitor visitor, void* user) noexcept {
    CY_ASSERT(visitor != nullptr);
    std::error_code code;
    const stdfs::path root(path);
    if (!stdfs::is_directory(root, code) || code) {
        return fail(ErrorCode::NotFound, "there is no such directory");
    }

    // Collected and sorted before visiting: see the declaration. The relative name is what the
    // visitor receives, so a recursive walk reports "textures/stone.ktx2" rather than an absolute
    // path that would differ between machines.
    struct Row {
        std::string name;
        bool is_directory;
        u64 size;
    };
    std::vector<Row> rows;

    auto collect = [&](const stdfs::directory_entry& entry) {
        std::error_code local;
        const bool directory = entry.is_directory(local);
        u64 size = 0;
        if (!directory) {
            const std::uintmax_t measured = entry.file_size(local);
            size = local ? 0 : static_cast<u64>(measured);
        }
        std::string name = stdfs::relative(entry.path(), root, local).generic_string();
        rows.push_back(Row{std::move(name), directory, size});
    };

    if (recursive) {
        for (stdfs::recursive_directory_iterator it(root, code), last; !code && it != last;
             it.increment(code)) {
            collect(*it);
        }
    } else {
        for (stdfs::directory_iterator it(root, code), last; !code && it != last;
             it.increment(code)) {
            collect(*it);
        }
    }
    if (code) {
        return make_unexpected(from_error_code(code, "the directory could not be enumerated"));
    }

    std::ranges::sort(rows, [](const Row& a, const Row& b) { return a.name < b.name; });
    for (const Row& row : rows) {
        DirectoryEntry entry;
        entry.name = row.name.c_str();
        entry.is_directory = row.is_directory;
        entry.size = row.size;
        if (!visitor(user, entry)) {
            break;
        }
    }
    return ok();
}

Status read_whole(const char* path, Array<u8>& out) noexcept {
    Expected<File, Error> file = File::open(path, FileMode::Read);
    if (!file) {
        return make_unexpected(file.error());
    }
    Expected<u64, Error> size = file.value().size();
    if (!size) {
        return make_unexpected(size.error());
    }
    out.clear();
    if (Status grown = out.resize(static_cast<usize>(size.value())); !grown) {
        return grown;
    }
    if (size.value() == 0) {
        return ok();
    }
    Expected<usize, Error> read = file.value().read(out.data(), out.size());
    if (!read) {
        return make_unexpected(read.error());
    }
    if (read.value() != out.size()) {
        return fail(ErrorCode::Io, "the file was shorter than its reported size");
    }
    return ok();
}

namespace {

/// `<path>.<pid>.<serial>.cytmp` — unique per process and per call, so two concurrent saves of one
/// file do not overwrite each other's temporary and then rename twice.
using TemporaryName = char[4096];

/// A new temporary beside `path` with the bytes in it, still open and not flushed.
Expected<File, Error> open_temporary(const char* path, const void* data, usize size,
                                     TemporaryName& temporary) noexcept {
    const int written =
        std::snprintf(temporary, sizeof(TemporaryName), "%s.%llu.%llu%s", path,
                      static_cast<unsigned long long>(
#if CY_ASSETS_POSIX_IO
                          ::getpid()
#elif CY_ASSETS_WIN32_IO
                          ::GetCurrentProcessId()
#else
                          0
#endif
                              ),
                      static_cast<unsigned long long>(next_temporary_serial()), kTemporarySuffix);
    if (written < 0 || static_cast<usize>(written) >= sizeof(TemporaryName)) {
        return fail(ErrorCode::InvalidArgument, "the path is too long for an atomic write");
    }

    Expected<File, Error> file = File::open(temporary, FileMode::Write);
    if (!file) {
        return file;
    }
    if (Status put = file.value().write(data, size); !put) {
        file.value().close();
        (void)remove_file(temporary);
        return make_unexpected(put.error());
    }
    return file;
}

Status write_temporary(const char* path, const void* data, usize size, Durability durability,
                       TemporaryName& temporary) noexcept {
    Expected<File, Error> file = open_temporary(path, data, size, temporary);
    if (!file) {
        return make_unexpected(file.error());
    }
    // Flushed BEFORE the rename. Without it the rename can be visible while the data is not, and
    // the interrupted-save guarantee would hold for the directory entry and not for the contents
    // it points at.
    const Status flushed = durability == Durability::Flushed ? file.value().flush() : ok();
    if (!flushed) {
        file.value().close();
        (void)remove_file(temporary);
    }
    return flushed;
}

/// Give `from` the name `to` unless `to` already exists, in one step: `AlreadyExists` when it
/// does, and the file at `to` is not touched. `from` is gone afterwards either way.
///
/// POSIX has no portable no-replace rename, but `link` refuses an existing name atomically; the
/// temporary's own name is then dropped. Windows' `MoveFileEx` without
/// `MOVEFILE_REPLACE_EXISTING` is the same operation.
Status move_file_no_replace(const char* from, const char* to) noexcept {
#if CY_ASSETS_POSIX_IO
    if (::link(from, to) == 0) {
        (void)remove_file(from);
        return ok();
    }
    const int code = errno;
    if (code == EEXIST) {
        (void)remove_file(from);
        return make_unexpected(Error{ErrorCode::AlreadyExists, "the file already exists", code});
    }
    if (code != EPERM && code != ENOTSUP) {
        (void)remove_file(from);
        return make_unexpected(Error{ErrorCode::Io, "the file could not be published", code});
    }
    // A filesystem without hard links (some network and FAT mounts). The check and the rename are
    // two steps here, so a racing writer can still be replaced — by a file of the same name, which
    // on POSIX is invisible to anyone holding the old one open.
    if (exists(to)) {
        (void)remove_file(from);
        return fail(ErrorCode::AlreadyExists, "the file already exists");
    }
    if (Status moved = move_file(from, to); !moved) {
        (void)remove_file(from);
        return moved;
    }
    return ok();
#elif CY_ASSETS_WIN32_IO
    if (::MoveFileExA(from, to, 0) != 0) {
        return ok();
    }
    const DWORD code = ::GetLastError();
    (void)remove_file(from);
    if (code == ERROR_ALREADY_EXISTS || code == ERROR_FILE_EXISTS) {
        return make_unexpected(
            Error{ErrorCode::AlreadyExists, "the file already exists", static_cast<i64>(code)});
    }
    return make_unexpected(
        Error{ErrorCode::Io, "the file could not be published", static_cast<i64>(code)});
#else
    (void)remove_file(from);
    (void)to;
    return fail(ErrorCode::Unsupported, "file access is not implemented for this platform");
#endif
}

}  // namespace

Status write_atomic(const char* path, const void* data, usize size,
                    Durability durability) noexcept {
    TemporaryName temporary = {};
    if (Status written = write_temporary(path, data, size, durability, temporary); !written) {
        return written;
    }
    if (Status moved = move_file(temporary, path); !moved) {
        (void)remove_file(temporary);
        return moved;
    }
    return ok();
}

StagedFile::~StagedFile() {
    drop();
}

void StagedFile::drop() noexcept {
    if (is_staged()) {
        file_.close();
        (void)remove_file(temporary_);
    }
}

Status StagedFile::write(const char* path, const void* data, usize size) noexcept {
    if (is_staged()) {
        return fail(ErrorCode::AlreadyExists, "a file is staged already");
    }
    const usize length = std::strlen(path);
    if (length >= sizeof(path_)) {
        return fail(ErrorCode::InvalidArgument, "the path is too long for an atomic write");
    }
    Expected<File, Error> file = open_temporary(path, data, size, temporary_);
    if (!file) {
        return make_unexpected(file.error());
    }
    std::memcpy(path_, path, length + 1U);
    file_ = std::move(file.value());
    return ok();
}

Status StagedFile::publish() noexcept {
    if (!is_staged()) {
        return fail(ErrorCode::NotFound, "no file is staged");
    }
    if (Status flushed = file_.flush(); !flushed) {
        drop();
        return flushed;
    }
    // Closed first: Windows does not move a file that is open.
    file_.close();
    Status moved = move_file(temporary_, path_);
    if (!moved) {
        (void)remove_file(temporary_);
    }
    return moved;
}

Status write_atomic_no_replace(const char* path, const void* data, usize size,
                               Durability durability) noexcept {
    TemporaryName temporary = {};
    if (Status written = write_temporary(path, data, size, durability, temporary); !written) {
        return written;
    }
    return move_file_no_replace(temporary, path);
}

Expected<usize, Error> discard_temporaries(const char* directory) noexcept {
    struct Sink {
        const char* directory;
        usize removed;
    } sink{directory, 0};

    Status walked = enumerate(
        directory, false,
        [](void* user, const DirectoryEntry& entry) noexcept {
            auto* state = static_cast<Sink*>(user);
            const std::string_view name(entry.name);
            const std::string_view suffix(kTemporarySuffix);
            if (entry.is_directory || name.size() <= suffix.size() ||
                name.substr(name.size() - suffix.size()) != suffix) {
                return true;
            }
            std::string full(state->directory);
            full += '/';
            full += entry.name;
            if (remove_file(full.c_str())) {
                ++state->removed;
            }
            return true;
        },
        &sink);
    if (!walked) {
        return make_unexpected(walked.error());
    }
    return sink.removed;
}

}  // namespace fs

}  // namespace cy::assets
