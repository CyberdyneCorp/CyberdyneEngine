#include <cy/core/assets/cooked_mount.h>

#include <cy/core/assets/package.h>
#include <cy/core/values/asset_id.h>

#include <string_view>

namespace cy::assets {
namespace {

constexpr std::string_view kExtension = kCookedAssetExtension;

/// `<id>.cyasset` → the id's text, or empty when the name is not a cooked asset's.
[[nodiscard]] std::string_view id_of_file(std::string_view name) noexcept {
    if (name.size() != cy::AssetId::kTextLength + kExtension.size() ||
        name.substr(cy::AssetId::kTextLength) != kExtension) {
        return {};
    }
    const std::string_view id = name.substr(0, cy::AssetId::kTextLength);
    return cy::AssetId::parse(id) ? id : std::string_view{};
}

}  // namespace

CookedDirectoryMount::CookedDirectoryMount(UniquePtr<DirectoryMount> files) noexcept
    : files_(std::move(files)) {}

Expected<UniquePtr<CookedDirectoryMount>, Error> CookedDirectoryMount::create(
    const char* directory) noexcept {
    Expected<UniquePtr<DirectoryMount>, Error> files =
        DirectoryMount::create(directory, MountKind::Project, false);
    if (!files) {
        return make_unexpected(files.error());
    }
    return make_unique<CookedDirectoryMount>(current_allocator(), std::move(files.value()));
}

Expected<VirtualPath, Error> CookedDirectoryMount::file_for(
    const VirtualPath& path) const noexcept {
    const std::string_view root(kPackageMountRoot);
    if (path.parent() != root) {
        return fail(ErrorCode::NotFound, "the cooked mount serves only the package root");
    }
    const std::string_view name = path.file_name();
    if (name.size() != cy::AssetId::kTextLength || !cy::AssetId::parse(name)) {
        // A variant's path, `<id>.<variant>`, lands here too: see the header.
        return fail(ErrorCode::NotFound, "the cooked mount serves an asset id and nothing else");
    }
    char file[cy::AssetId::kTextLength + 16] = {};
    name.copy(file, name.size());
    kExtension.copy(file + name.size(), kExtension.size());
    return VirtualPath::normalise(std::string_view(file, name.size() + kExtension.size()));
}

bool CookedDirectoryMount::contains(const VirtualPath& path) const noexcept {
    Expected<VirtualPath, Error> file = file_for(path);
    return file.has_value() && files_->contains(*file);
}

Expected<u64, Error> CookedDirectoryMount::size_of(const VirtualPath& path) const noexcept {
    Expected<VirtualPath, Error> file = file_for(path);
    if (!file) {
        return make_unexpected(file.error());
    }
    return files_->size_of(*file);
}

Status CookedDirectoryMount::read(const VirtualPath& path, u64 offset, void* destination,
                                  usize size) const noexcept {
    Expected<VirtualPath, Error> file = file_for(path);
    if (!file) {
        return make_unexpected(file.error());
    }
    return files_->read(*file, offset, destination, size);
}

Status CookedDirectoryMount::enumerate(const VirtualPath& directory, bool /*recursive*/,
                                       VirtualVisitor visitor, void* user) const noexcept {
    if (directory.view() != std::string_view(kPackageMountRoot)) {
        return fail(ErrorCode::NotFound, "the cooked mount has no such directory");
    }
    struct Relay {
        VirtualVisitor visitor;
        void* user;
    } relay{visitor, user};
    Expected<VirtualPath, Error> top = VirtualPath::normalise("");
    if (!top) {
        return make_unexpected(top.error());
    }
    return files_->enumerate(
        *top, false,
        [](void* state, const VirtualEntry& entry) noexcept {
            auto* relayed = static_cast<Relay*>(state);
            const std::string_view id = entry.is_directory ? std::string_view{}
                                                           : id_of_file(entry.path->file_name());
            if (id.empty()) {
                return true;  // a sidecar, a temporary file, a directory: not a cooked asset
            }
            Expected<cy::AssetId, Error> parsed = cy::AssetId::parse(id);
            Expected<VirtualPath, Error> served =
                parsed ? package_entry_path(*parsed, VariantKey::any())
                       : Expected<VirtualPath, Error>(make_unexpected(parsed.error()));
            if (!served) {
                return true;
            }
            VirtualEntry reported = entry;
            reported.path = &served.value();
            return relayed->visitor(relayed->user, reported);
        },
        &relay);
}

}  // namespace cy::assets
