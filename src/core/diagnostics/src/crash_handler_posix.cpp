// The POSIX half of the crash path: Linux, macOS and every other platform with sigaction().
//
// Selected by the build, not by an #ifdef in a shared file. Everything called from the handler is
// async-signal-safe: sigaction(), write(), open(), _exit(), and backtrace(), which allocates
// nothing once glibc has loaded its unwinder: the installation makes the first call. The handler
// runs on its own stack, because a stack overflow is one of the faults it must survive long enough
// to report.
//
// ================================================================================================
// WHY THE BACKTRACE IS NOT WRITTEN BY backtrace_symbols_fd()
// ================================================================================================
//
// `diagnostics-profiling-and-crash` — "WHEN any produced trace, log or crash artefact is inspected
// for strings THEN it SHALL contain no absolute path from the build machine, and the check SHALL be
// a gate rather than a review". The artefact's own header declares it `potentially-personal` and it
// is prepared to leave the machine, so this is a leak rather than an untidiness.
//
// `backtrace_symbols_fd()` writes each frame as `<module>(<symbol>+<offset>)[<address>]`, and
// `<module>` is the path the loader resolved — which for an installed binary, a continuous
// integration runner or a double-clicked game is an absolute path carrying the account name. M9's
// `m9:crash-artefact-paths` criterion is the gate that found it, and it reported green for one
// evaluation only because the probe happened to be invoked by a RELATIVE path.
//
// So the frames are written here instead: a BASENAME, an offset within the module, and the absolute
// address. The name and the load base come from a module table captured when the handler is
// INSTALLED, because `dl_iterate_phdr()` takes the loader's lock and is not async-signal-safe —
// the fault path only reads a fixed array, exactly as it does for breadcrumbs and health.
//
// What is lost is the symbol name glibc could sometimes resolve from the dynamic table; what is
// gained is that `tools/trace/crash_inspect.py --symbolicate` reads the same offsets against the
// symbols the build archived, on a machine that has them, which is what the specification says
// symbolication is for.

#include "platform_bits.h"

#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <cstring>

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/utsname.h>
#include <unistd.h>

#if defined(__has_include)
#    if __has_include(<execinfo.h>)
#        define CY_DIAG_HAVE_EXECINFO 1
#    endif
#endif
#ifdef CY_DIAG_HAVE_EXECINFO
#    include <execinfo.h>
#endif

// `link.h` is where `dl_iterate_phdr()` and `dl_phdr_info` live on glibc, musl, the BSDs and
// (since 10.15) Apple's dyld. Absent, the module table is empty and every frame is written as an
// absolute address with no name — narrower, and still carrying no path, which is the property this
// file exists to keep.
#if defined(__has_include)
#    if __has_include(<link.h>)
#        define CY_DIAG_HAVE_DL_ITERATE_PHDR 1
#    endif
#endif
#ifdef CY_DIAG_HAVE_DL_ITERATE_PHDR
#    include <link.h>
#endif
#if defined(__APPLE__)
#    include <mach-o/dyld.h>
#    include <mach-o/loader.h>
#    include <mach/thread_status.h>
#    include <pthread.h>
#    include <sys/sysctl.h>
#    include <sys/ucontext.h>
#elif defined(__linux__)
#    include <sys/syscall.h>
#    include <ucontext.h>
#endif

namespace cy::diag {
namespace {

/// The faults worth taking over. SIGABRT is included because a fatal assertion arrives that way,
/// and a report is more useful than a core file nobody has the symbols for.
constexpr i32 kFaults[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT};
constexpr u32 kFaultCount = sizeof(kFaults) / sizeof(kFaults[0]);
constexpr u32 kMaxFrames = 64;

struct sigaction g_previous[kFaultCount];
bool g_installed = false;
/// The interrupted thread's `ucontext_t`, handed from the fault handler to the backtrace; null
/// outside a fault, which is when `write_crash_report` is called by a test.
void* g_fault_context = nullptr;
// SIGSTKSZ is not a constant on glibc 2.34 and later, so the size is stated here.
constexpr u32 kAlternateStackBytes = 65536;
char g_alternate_stack[kAlternateStackBytes];

// --- The module table ---------------------------------------------------------------------------
//
// Fixed storage, filled once at installation and read-only afterwards, so the fault path touches no
// loader lock and no allocator. Ninety-six entries covers a game's shared-object set with room to
// spare; a process with more loses the tail, and the frames in it are written with no name rather
// than with a wrong one.

constexpr u32 kMaxModules = 96;
/// Long enough for the longest basename anything links against here; a longer one is truncated,
/// which loses characters rather than leaking a directory.
constexpr u32 kModuleNameCapacity = 64;
/// A GNU build-id is a SHA-1 of twenty bytes and a Mach-O UUID sixteen.
constexpr u32 kModuleIdBytes = 20;

struct ModuleEntry {
    u64 base = 0;  ///< the load bias: an address minus this is the offset addr2line wants
    u64 low = 0;   ///< the mapped span, so a frame is attributed to exactly one module
    u64 high = 0;
    char name[kModuleNameCapacity] = {};  ///< BASENAME ONLY — see the header comment
    u8 id[kModuleIdBytes] = {};           ///< what the linker stamped the module with
    u32 id_bytes = 0;
};

ModuleEntry g_modules[kMaxModules];
u32 g_module_count = 0;

/// Copy the part of `path` after the last separator. The whole point of this file: a directory is
/// never copied, so there is nothing to redact later.
void copy_basename(char* out, u32 capacity, const char* path) noexcept {
    const char* name = path;
    for (const char* cursor = path; *cursor != '\0'; ++cursor) {
        if (*cursor == '/') {
            name = cursor + 1;
        }
    }
    u32 length = 0;
    while (name[length] != '\0' && length + 1 < capacity) {
        out[length] = name[length];
        ++length;
    }
    out[length] = '\0';
}

/// The main executable's own name. `dl_iterate_phdr()` reports it with an EMPTY `dlpi_name`, and a
/// frame in the program itself is the one a reader cares about most, so it is resolved here — at
/// installation, where reading a file is allowed — rather than left as `<unknown>`.
void main_module_name(char* out, u32 capacity) noexcept {
    out[0] = '\0';
#if defined(__linux__)
    char resolved[512];
    const ssize_t length = ::readlink("/proc/self/exe", resolved, sizeof(resolved) - 1);
    if (length > 0) {
        resolved[length] = '\0';
        copy_basename(out, capacity, resolved);
        return;
    }
#elif defined(__APPLE__)
    char resolved[1024];
    uint32_t size = sizeof(resolved);
    if (::_NSGetExecutablePath(resolved, &size) == 0) {
        copy_basename(out, capacity, resolved);
        return;
    }
#endif
    copy_basename(out, capacity, "main-executable");
}

#ifdef CY_DIAG_HAVE_DL_ITERATE_PHDR
/// The GNU build-id, out of the loaded object's own notes. It is the key `tools/build/symbols.py`
/// archives a stripped binary's symbols under, so a report that carries it finds them by itself.
void collect_build_id(const struct dl_phdr_info& info, ModuleEntry& entry) noexcept {
    constexpr u32 kNoteGnuBuildId = 3;
    struct NoteHeader {
        u32 name_bytes;
        u32 payload_bytes;
        u32 type;
    };
    for (u16 index = 0; index < info.dlpi_phnum; ++index) {
        const auto& header = info.dlpi_phdr[index];
        if (header.p_type != PT_NOTE) {
            continue;
        }
        const u64 align = header.p_align > 4 ? 8 : 4;
        // NOLINTNEXTLINE(performance-no-int-to-ptr): the loader reports addresses as integers.
        const auto* notes = reinterpret_cast<const u8*>(info.dlpi_addr + header.p_vaddr);
        u64 at = 0;
        while (at + sizeof(NoteHeader) <= header.p_memsz) {
            NoteHeader note{};
            std::memcpy(&note, notes + at, sizeof(note));
            const u64 name = at + sizeof(note);
            const u64 payload = name + ((note.name_bytes + (align - 1)) & ~(align - 1));
            if (payload + note.payload_bytes > header.p_memsz) {
                break;
            }
            if (note.type == kNoteGnuBuildId && note.name_bytes == 4 &&
                std::memcmp(notes + name, "GNU", 4) == 0 && note.payload_bytes <= kModuleIdBytes) {
                std::memcpy(entry.id, notes + payload, note.payload_bytes);
                entry.id_bytes = note.payload_bytes;
                return;
            }
            at = payload + ((note.payload_bytes + (align - 1)) & ~(align - 1));
        }
    }
}

/// One loaded object. Returns non-zero to stop the walk, which is how the table's bound is enforced
/// without a partial entry being left behind.
int collect_module(struct dl_phdr_info* info, size_t /*size*/, void* /*user*/) noexcept {
    if (g_module_count >= kMaxModules) {
        return 1;
    }
    u64 low = 0;
    u64 high = 0;
    bool mapped = false;
    for (u16 index = 0; index < info->dlpi_phnum; ++index) {
        // `auto` rather than `ElfW(Phdr)`: the macro expands to a type whose reference spelling
        // the formatter cannot parse, and the type is right there on the line it comes from.
        const auto& header = info->dlpi_phdr[index];
        if (header.p_type != PT_LOAD) {
            continue;
        }
        const u64 start = static_cast<u64>(info->dlpi_addr) + static_cast<u64>(header.p_vaddr);
        const u64 end = start + static_cast<u64>(header.p_memsz);
        if (!mapped || start < low) {
            low = start;
        }
        if (!mapped || end > high) {
            high = end;
        }
        mapped = true;
    }
    if (!mapped || low >= high) {
        return 0;  // a linker map entry with nothing loaded behind it attributes no frame
    }

    ModuleEntry& entry = g_modules[g_module_count];
    entry = ModuleEntry{};
    collect_build_id(*info, entry);
    entry.base = static_cast<u64>(info->dlpi_addr);
    entry.low = low;
    entry.high = high;
    if (info->dlpi_name != nullptr && info->dlpi_name[0] != '\0') {
        copy_basename(entry.name, kModuleNameCapacity, info->dlpi_name);
    } else {
        main_module_name(entry.name, kModuleNameCapacity);
    }
    ++g_module_count;
    return 0;
}
#endif

#if defined(__APPLE__) && !defined(CY_DIAG_HAVE_DL_ITERATE_PHDR)
/// Darwin does not provide `dl_iterate_phdr()`. Walk dyld's image table at installation instead,
/// and derive each mapped span from the Mach-O segment commands while it is safe to consult dyld.
void collect_apple_modules() noexcept {
    const uint32_t image_count = ::_dyld_image_count();
    for (uint32_t image = 0; image < image_count && g_module_count < kMaxModules; ++image) {
        const mach_header* header = ::_dyld_get_image_header(image);
        if (header == nullptr || header->magic != MH_MAGIC_64) {
            continue;
        }
        const auto* header64 = reinterpret_cast<const mach_header_64*>(header);
        const auto* command = reinterpret_cast<const load_command*>(header64 + 1);
        const auto slide = static_cast<i64>(::_dyld_get_image_vmaddr_slide(image));
        u64 low = 0;
        u64 high = 0;
        bool mapped = false;
        const uuid_command* uuid = nullptr;
        for (uint32_t index = 0; index < header64->ncmds; ++index) {
            if (command->cmd == LC_UUID) {
                uuid = reinterpret_cast<const uuid_command*>(command);
            }
            if (command->cmd == LC_SEGMENT_64) {
                const auto* segment = reinterpret_cast<const segment_command_64*>(command);
                if (segment->vmsize != 0 && segment->initprot != VM_PROT_NONE) {
                    const auto start = static_cast<u64>(static_cast<i64>(segment->vmaddr) + slide);
                    const auto end = start + static_cast<u64>(segment->vmsize);
                    if (!mapped || start < low) {
                        low = start;
                    }
                    if (!mapped || end > high) {
                        high = end;
                    }
                    mapped = true;
                }
            }
            command = reinterpret_cast<const load_command*>(reinterpret_cast<const char*>(command) +
                                                            command->cmdsize);
        }
        if (!mapped || low >= high) {
            continue;
        }

        ModuleEntry& entry = g_modules[g_module_count++];
        entry = ModuleEntry{};
        if (uuid != nullptr) {
            std::memcpy(entry.id, uuid->uuid, sizeof(uuid->uuid));
            entry.id_bytes = sizeof(uuid->uuid);
        }
        entry.base = reinterpret_cast<u64>(header);
        entry.low = low;
        entry.high = high;
        const char* path = ::_dyld_get_image_name(image);
        if (path != nullptr && path[0] != '\0') {
            copy_basename(entry.name, kModuleNameCapacity, path);
        } else {
            main_module_name(entry.name, kModuleNameCapacity);
        }
    }
}
#endif

/// Capture the table. Called from `platform_install_crash_handler()` — before the guard that makes
/// a second installation a no-op, so a process that reinstalls after dlopen()ing something sees it.
void capture_module_table() noexcept {
    g_module_count = 0;
#ifdef CY_DIAG_HAVE_DL_ITERATE_PHDR
    ::dl_iterate_phdr(&collect_module, nullptr);
#elif defined(__APPLE__)
    collect_apple_modules();
#endif
}

/// The module an address falls in, or null. A linear walk over at most ninety-six entries, which is
/// what "allocates nothing and takes no lock" costs and is unmeasurable against writing the file.
const ModuleEntry* module_for(u64 address) noexcept {
    for (u32 index = 0; index < g_module_count; ++index) {
        const ModuleEntry& entry = g_modules[index];
        if (address >= entry.low && address < entry.high) {
            return &entry;
        }
    }
    return nullptr;
}

// --- Formatting, by hand ------------------------------------------------------------------------
//
// The same reason crash_report.cpp formats by hand: the fault path calls no variadic printer. These
// are local rather than shared because they compose into a line buffer, not into a descriptor, so
// one frame is one write() and a report interleaved with another writer's output stays readable.

void append_text(char* out, u32 capacity, u32& length, const char* text) noexcept {
    for (const char* cursor = text; *cursor != '\0' && length + 1 < capacity; ++cursor) {
        out[length++] = *cursor;
    }
    out[length] = '\0';
}

void append_decimal(char* out, u32 capacity, u32& length, u64 value) noexcept {
    char digits[24];
    u32 index = sizeof(digits);
    digits[--index] = '\0';
    do {
        digits[--index] = static_cast<char>('0' + (value % 10));
        value /= 10;
    } while (value != 0 && index > 0);
    append_text(out, capacity, length, digits + index);
}

/// Sixteen nibbles, always, so that a column of addresses lines up and `crash_inspect.py`'s pattern
/// has one shape to match.
void append_hex(char* out, u32 capacity, u32& length, u64 value) noexcept {
    static const char kDigits[] = "0123456789abcdef";
    char text[19];
    text[0] = '0';
    text[1] = 'x';
    for (u32 index = 0; index < 16; ++index) {
        text[2 + index] = kDigits[(value >> (60U - (index * 4U))) & 0xFU];
    }
    text[18] = '\0';
    append_text(out, capacity, length, text);
}

/// ` id=<lowercase hex>`, or nothing for a module with no identifier.
void append_id(char* out, u32 capacity, u32& length, const ModuleEntry& entry) noexcept {
    static const char kDigits[] = "0123456789abcdef";
    if (entry.id_bytes == 0) {
        return;
    }
    append_text(out, capacity, length, " id=");
    for (u32 index = 0; index < entry.id_bytes; ++index) {
        const char pair[] = {kDigits[entry.id[index] >> 4U], kDigits[entry.id[index] & 0xFU], '\0'};
        append_text(out, capacity, length, pair);
    }
}

void handle_fault(int number, siginfo_t* info, void* context) {
    g_fault_context = context;
    CrashSignal signal{};
    signal.number = number;
    signal.code = (info != nullptr) ? info->si_code : 0;
    signal.fault_address = (info != nullptr) ? info->si_addr : nullptr;
    signal.description = platform_fault_name(number);

    const i32 handle = platform_create_file_new(crash_report_path());
    if (handle >= 0) {
        write_crash_report_to_fd(handle, signal);
        platform_close_file(handle);
    }

    // Restore the previous disposition and re-raise, so the process dies the way it would have and
    // a debugger or a core dump still sees the original fault.
    platform_uninstall_crash_handler();
    ::raise(number);
}

#if defined(__APPLE__)
/// The interrupted thread's frames, walked from the signal context through the frame-pointer chain.
///
/// WHY NOT backtrace(). Darwin's walks frame records only while they lie inside the CALLING
/// thread's stack, and the fault handler runs on the alternate stack — so from here it stopped at
/// once and every macOS report said "<no backtrace available on this platform>". Both Apple ABIs
/// keep a frame pointer, so the chain is there: each record is {previous fp, return address}. The
/// walk stays inside the faulting thread's stack bounds and only moves towards the stack's top, so
/// a damaged chain ends the backtrace rather than the handler.
u32 collect_apple_frames(const void* context, u64* frames, u32 capacity) noexcept {
    if (context == nullptr || capacity == 0) {
        return 0;
    }
    const auto* interrupted = static_cast<const ucontext_t*>(context);
#    if defined(__arm64__) || defined(__aarch64__)
    // Pointer authentication signs the saved return addresses; user-space addresses on Darwin fit
    // in 47 bits, so the mask is what `ptrauth_strip` would leave.
    constexpr u64 kAddressMask = 0x00007FFFFFFFFFFFULL;
    const u64 pc = static_cast<u64>(arm_thread_state64_get_pc(interrupted->uc_mcontext->__ss));
    u64 fp = static_cast<u64>(arm_thread_state64_get_fp(interrupted->uc_mcontext->__ss));
#    elif defined(__x86_64__)
    constexpr u64 kAddressMask = ~0ULL;
    const u64 pc = interrupted->uc_mcontext->__ss.__rip;
    u64 fp = interrupted->uc_mcontext->__ss.__rbp;
#    else
    return 0;
#    endif
    pthread_t self = ::pthread_self();
    const auto top = reinterpret_cast<u64>(::pthread_get_stackaddr_np(self));
    const u64 bottom = top - static_cast<u64>(::pthread_get_stacksize_np(self));

    u32 count = 0;
    frames[count++] = pc & kAddressMask;
    while (count < capacity && fp >= bottom && fp + (2 * sizeof(u64)) <= top &&
           (fp % sizeof(u64)) == 0) {
        const auto* record = reinterpret_cast<const u64*>(fp);
        const u64 next = record[0];
        const u64 returned = record[1] & kAddressMask;
        if (returned == 0) {
            break;
        }
        frames[count++] = returned;
        if (next <= fp) {
            break;
        }
        fp = next;
    }
    return count;
}
#endif

/// glibc's first backtrace() loads libgcc_s, which allocates and takes the loader's lock: in a
/// handler, a hang for a process that died inside malloc(). So the first is made while it is well.
void load_unwinder() noexcept {
#ifdef CY_DIAG_HAVE_EXECINFO
    void* frame[1];
    (void)::backtrace(frame, 1);
#endif
}

/// The frames to write: the interrupted thread's, from the context where the platform needs it.
u32 collect_frames(u64* frames, u32 capacity) noexcept {
#if defined(__APPLE__)
    if (g_fault_context != nullptr) {
        return collect_apple_frames(g_fault_context, frames, capacity);
    }
#endif
#ifdef CY_DIAG_HAVE_EXECINFO
    void* raw[kMaxFrames];
    const int taken =
        ::backtrace(raw, static_cast<int>(capacity < kMaxFrames ? capacity : kMaxFrames));
    if (taken <= 0) {
        return 0;
    }
    for (int index = 0; index < taken; ++index) {
        frames[index] = reinterpret_cast<u64>(raw[index]);
    }
    return static_cast<u32>(taken);
#else
    (void)frames;
    (void)capacity;
    return 0;
#endif
}

}  // namespace

u32 platform_process_id() noexcept {
    return static_cast<u32>(::getpid());
}

u64 platform_thread_id() noexcept {
#if defined(__linux__)
    return static_cast<u64>(::syscall(SYS_gettid));
#elif defined(__APPLE__)
    uint64_t id = 0;
    ::pthread_threadid_np(nullptr, &id);
    return static_cast<u64>(id);
#else
    return 0;
#endif
}

SystemDescription platform_describe_system() noexcept {
    SystemDescription description;
    struct utsname name{};
    if (::uname(&name) == 0) {
        // Not `nodename`: a machine is often named after its owner.
        u32 length = 0;
        append_text(description.os, sizeof(description.os), length, name.sysname);
        append_text(description.os, sizeof(description.os), length, " ");
        append_text(description.os, sizeof(description.os), length, name.release);
        append_text(description.os, sizeof(description.os), length, " ");
        append_text(description.os, sizeof(description.os), length, name.machine);
    }
    const long processors = ::sysconf(_SC_NPROCESSORS_ONLN);
    description.processors = processors > 0 ? static_cast<u32>(processors) : 0;
#if defined(__APPLE__)
    uint64_t bytes = 0;
    size_t size = sizeof(bytes);
    if (::sysctlbyname("hw.memsize", &bytes, &size, nullptr, 0) == 0) {
        description.memory_bytes = static_cast<u64>(bytes);
    }
#elif defined(_SC_PHYS_PAGES)
    const long pages = ::sysconf(_SC_PHYS_PAGES);
    const long page_bytes = ::sysconf(_SC_PAGESIZE);
    if (pages > 0 && page_bytes > 0) {
        description.memory_bytes = static_cast<u64>(pages) * static_cast<u64>(page_bytes);
    }
#endif
    return description;
}

bool platform_fault_registers(u64& program_counter, u64& stack_pointer) noexcept {
    if (g_fault_context == nullptr) {
        return false;
    }
    [[maybe_unused]] const auto* interrupted = static_cast<const ucontext_t*>(g_fault_context);
#if defined(__linux__) && defined(__x86_64__)
    program_counter = static_cast<u64>(interrupted->uc_mcontext.gregs[REG_RIP]);
    stack_pointer = static_cast<u64>(interrupted->uc_mcontext.gregs[REG_RSP]);
    return true;
#elif defined(__linux__) && defined(__aarch64__)
    program_counter = static_cast<u64>(interrupted->uc_mcontext.pc);
    stack_pointer = static_cast<u64>(interrupted->uc_mcontext.sp);
    return true;
#elif defined(__APPLE__) && defined(__aarch64__)
    program_counter = static_cast<u64>(arm_thread_state64_get_pc(interrupted->uc_mcontext->__ss));
    stack_pointer = static_cast<u64>(arm_thread_state64_get_sp(interrupted->uc_mcontext->__ss));
    return true;
#elif defined(__APPLE__) && defined(__x86_64__)
    program_counter = interrupted->uc_mcontext->__ss.__rip;
    stack_pointer = interrupted->uc_mcontext->__ss.__rsp;
    return true;
#else
    program_counter = 0;
    stack_pointer = 0;
    return false;
#endif
}

bool platform_make_directories(const char* path) noexcept {
    if (path == nullptr || path[0] == '\0') {
        return false;
    }
    char buffer[512];
    std::strncpy(buffer, path, sizeof(buffer) - 1);
    buffer[sizeof(buffer) - 1] = '\0';
    for (char* cursor = buffer + 1; *cursor != '\0'; ++cursor) {
        if (*cursor != '/') {
            continue;
        }
        *cursor = '\0';
        if (::mkdir(buffer, 0755) != 0 && errno != EEXIST) {
            return false;
        }
        *cursor = '/';
    }
    return ::mkdir(buffer, 0755) == 0 || errno == EEXIST;
}

void platform_default_crash_directory(char* buffer, u32 capacity) noexcept {
    const char* override_path = std::getenv("CY_CRASH_DIR");
    if (override_path != nullptr && override_path[0] != '\0') {
        std::strncpy(buffer, override_path, capacity - 1);
        return;
    }
    const char* state_home = std::getenv("XDG_STATE_HOME");
    const char* home = std::getenv("HOME");
    buffer[0] = '\0';
    if (state_home != nullptr && state_home[0] != '\0') {
        std::strncpy(buffer, state_home, capacity - 1);
        std::strncat(buffer, "/cyberdyne/crashes", capacity - std::strlen(buffer) - 1);
    } else if (home != nullptr && home[0] != '\0') {
        std::strncpy(buffer, home, capacity - 1);
        std::strncat(buffer, "/.local/state/cyberdyne/crashes", capacity - std::strlen(buffer) - 1);
    } else {
        std::strncpy(buffer, ".", capacity - 1);
    }
}

i32 platform_create_file(const char* path) noexcept {
    return static_cast<i32>(::open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644));
}

i32 platform_create_file_new(const char* path) noexcept {
    return static_cast<i32>(::open(path, O_WRONLY | O_CREAT | O_EXCL, 0644));
}

void platform_close_file(i32 handle) noexcept {
    if (handle >= 0) {
        ::close(handle);
    }
}

i64 platform_write(i32 handle, const void* data, usize bytes) noexcept {
    if (handle < 0) {
        return -1;
    }
    return static_cast<i64>(::write(handle, data, bytes));
}

u32 platform_write_module_table(i32 handle) noexcept {
    for (u32 index = 0; index < g_module_count; ++index) {
        const ModuleEntry& entry = g_modules[index];
        char line[160];
        u32 length = 0;
        append_text(line, sizeof(line), length, "  ");
        append_text(line, sizeof(line), length, entry.name);
        append_text(line, sizeof(line), length, " base=");
        append_hex(line, sizeof(line), length, entry.base);
        append_id(line, sizeof(line), length, entry);
        append_text(line, sizeof(line), length, "\n");
        platform_write(handle, line, length);
    }
    return g_module_count;
}

u32 platform_write_backtrace(i32 handle) noexcept {
    u64 frames[kMaxFrames];
    const u32 count = collect_frames(frames, kMaxFrames);
    // One line per frame, written here rather than by backtrace_symbols_fd(): basename, offset
    // within the module, absolute address. `crash_inspect.py` reads the offset; the address is kept
    // because it is what a core file and a debugger agree with, and it names no file.
    for (u32 index = 0; index < count; ++index) {
        const u64 address = frames[index];
        const ModuleEntry* module = module_for(address);
        char line[160];
        u32 length = 0;
        append_text(line, sizeof(line), length, "  #");
        append_decimal(line, sizeof(line), length, static_cast<u64>(index));
        append_text(line, sizeof(line), length, " ");
        append_text(line, sizeof(line), length, (module != nullptr) ? module->name : "<unknown>");
        append_text(line, sizeof(line), length, "+");
        append_hex(line, sizeof(line), length, (module != nullptr) ? (address - module->base) : 0U);
        append_text(line, sizeof(line), length, " pc=");
        append_hex(line, sizeof(line), length, address);
        append_text(line, sizeof(line), length, "\n");
        platform_write(handle, line, length);
    }
    return count;
}

u32 platform_install_crash_handler() noexcept {
    // Before the idempotence guard, deliberately: reinstalling is how a process that has dlopen()ed
    // a module since the first install gets it into the table, and the walk is the only part of
    // this function that is not already a no-op the second time.
    capture_module_table();
    if (g_installed) {
        return kFaultCount;
    }
    load_unwinder();
    stack_t alternate{};
    alternate.ss_sp = g_alternate_stack;
    alternate.ss_size = sizeof(g_alternate_stack);
    ::sigaltstack(&alternate, nullptr);

    struct sigaction action{};
    action.sa_flags = SA_SIGINFO | SA_ONSTACK;
    action.sa_sigaction = &handle_fault;
    sigemptyset(&action.sa_mask);

    u32 taken = 0;
    for (u32 index = 0; index < kFaultCount; ++index) {
        if (::sigaction(kFaults[index], &action, &g_previous[index]) == 0) {
            ++taken;
        }
    }
    g_installed = true;
    return taken;
}

void platform_uninstall_crash_handler() noexcept {
    if (!g_installed) {
        return;
    }
    for (u32 index = 0; index < kFaultCount; ++index) {
        ::sigaction(kFaults[index], &g_previous[index], nullptr);
    }
    g_installed = false;
}

const char* platform_fault_name(i32 number) noexcept {
    switch (number) {
        case SIGSEGV:
            return "SIGSEGV";
        case SIGBUS:
            return "SIGBUS";
        case SIGILL:
            return "SIGILL";
        case SIGFPE:
            return "SIGFPE";
        case SIGABRT:
            return "SIGABRT";
        case 0:
            return "none";
        default:
            return "signal";
    }
}

}  // namespace cy::diag
