// SPDX-License-Identifier: MIT
#ifndef CY_CORE_ASSETS_COOKED_MOUNT_H
#define CY_CORE_ASSETS_COOKED_MOUNT_H
// The importer's loose output, where the asset system looks for an asset. M11.e,
// `core-assets-and-io` — "Hot reload".
//
// `ImportPipeline` publishes every cooked asset as `<output>/<32 hex id>.cyasset` — the editor's
// `<project>/.cy/cooked/` — and `AssetSystem` reads an asset that is not in a package from
// `packaged/<32 hex id>`, the path `package_entry_path` spells. Nothing joined the two, so a
// running editor could import a texture and could not load it through the asset system: every
// consumer read the file by hand, outside the residency, the `Ref`s and the reload that "Hot
// reload" is about. The live import session's reload therefore found nothing resident to replace.
//
// This mount is the join. It serves `<directory>/<id>.cyasset` at `packaged/<id>`, read-only, so an
// editor mounts its cooked directory once and every import, re-import and reload goes through the
// one asset system. A package mounted at a higher priority still wins, because both answer the same
// path and the namespace resolves by priority — a cooked package and the editor's loose output
// cannot give two answers for one id.
//
// Only the variant-free path is served. The pipeline writes one variant per output directory (the
// one its settings name) and names the file by id alone, so a request for `packaged/<id>.<variant>`
// is not this mount's to answer.

#include <cy/core/assets/vfs.h>
#include <cy/core/base/expected.h>
#include <cy/core/memory/ownership.h>

namespace cy::assets {

/// The extension `ImportPipeline` gives a published cooked asset.
inline constexpr const char* kCookedAssetExtension = ".cyasset";

class CookedDirectoryMount final : public Mount {
public:
    /// `directory` is a native path, and must exist: a mount that serves nothing is a configuration
    /// error that would surface much later as a missing asset.
    [[nodiscard]] static Expected<UniquePtr<CookedDirectoryMount>, Error> create(
        const char* directory) noexcept;

    [[nodiscard]] MountKind kind() const noexcept override { return MountKind::Project; }
    [[nodiscard]] const char* name() const noexcept override { return "cooked"; }
    [[nodiscard]] bool contains(const VirtualPath& path) const noexcept override;
    [[nodiscard]] Expected<u64, Error> size_of(const VirtualPath& path) const noexcept override;
    [[nodiscard]] Status read(const VirtualPath& path, u64 offset, void* destination,
                              usize size) const noexcept override;
    /// Every cooked asset in the directory, as `packaged/<id>`. Only the package root is a
    /// directory here.
    [[nodiscard]] Status enumerate(const VirtualPath& directory, bool recursive,
                                   VirtualVisitor visitor, void* user) const noexcept override;

    /// The file a package entry path names in the directory, or NotFound for a path this mount does
    /// not serve. Public so a test can say which file a load read.
    [[nodiscard]] static Expected<VirtualPath, Error> file_for(const VirtualPath& path) noexcept;

    /// Public only because `make_unique` constructs it; `create()` is how one is made.
    explicit CookedDirectoryMount(UniquePtr<DirectoryMount> files) noexcept;

private:
    UniquePtr<DirectoryMount> files_;
};

}  // namespace cy::assets

#endif  // CY_CORE_ASSETS_COOKED_MOUNT_H
