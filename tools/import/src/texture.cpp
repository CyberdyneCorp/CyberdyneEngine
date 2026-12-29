#include <cy/import/texture.h>

#include <cy/import/block_encode.h>

#include <utility>

#include "image_ops.h"
#include "record_bytes.h"

namespace cy::import {
namespace {

// --- Options -------------------------------------------------------------------------------------

constexpr std::string_view kUsageChoices[] = {"colour", "normal-map", "data", "hdr", "ui"};
constexpr std::string_view kAlphaChoices[] = {"opaque", "straight", "premultiplied"};
constexpr std::string_view kWrapChoices[] = {"repeat", "clamp", "mirror"};
constexpr std::string_view kNormalConventionChoices[] = {"opengl", "directx"};

constexpr OptionSpec kTextureOptions[] = {
    {"usage", OptionType::Enumeration, OptionValue::of_enumeration("colour"),
     "What the texture is for. Decides the cooked format and the colour space, and is declared "
     "rather than guessed from the file's name.",
     Span<const std::string_view>(kUsageChoices), 0.0, 0.0},
    {"srgb",
     OptionType::Bool,
     OptionValue::of_bool(true),
     "Whether the source pixels are sRGB-encoded. Meaningful for colour and interface art; a "
     "normal "
     "map or a mask that claims sRGB is a mistake the importer reports.",
     {},
     0.0,
     0.0},
    {"max-resolution",
     OptionType::Int,
     OptionValue::of_int(4096),
     "The longest edge the cooked texture may have. A larger source is halved until it fits, which "
     "is how a platform budget is applied without editing the source.",
     {},
     1.0,
     16384.0},
    {"generate-mips",
     OptionType::Bool,
     OptionValue::of_bool(true),
     "Whether to produce the full mip chain. Off for an interface texture drawn at one size, where "
     "the chain is memory nothing samples.",
     {},
     0.0,
     0.0},
    {"preserve-alpha-coverage",
     OptionType::Bool,
     OptionValue::of_bool(false),
     "Rescale each mip's alpha so that the share of pixels passing an alpha-test threshold matches "
     "the base level. Foliage cut-outs thin out and disappear in the distance without it.",
     {},
     0.0,
     0.0},
    {"alpha", OptionType::Enumeration, OptionValue::of_enumeration("straight"),
     "How the alpha channel relates to the colour channels: opaque (ignore it), straight, or "
     "already "
     "premultiplied.",
     Span<const std::string_view>(kAlphaChoices), 0.0, 0.0},
    {"wrap", OptionType::Enumeration, OptionValue::of_enumeration("repeat"),
     "How sampling behaves outside [0, 1]. Recorded with the cooked texture so a material need not "
     "restate it.",
     Span<const std::string_view>(kWrapChoices), 0.0, 0.0},
    {"normal-convention", OptionType::Enumeration, OptionValue::of_enumeration("opengl"),
     "Which way the green channel of a normal map points. DirectX-orientation maps are converted "
     "at "
     "import so that every mesh's generated tangents agree with every normal map.",
     Span<const std::string_view>(kNormalConventionChoices), 0.0, 0.0},
    {"streamable",
     OptionType::Bool,
     OptionValue::of_bool(true),
     "Whether the cooked texture may have its high mips streamed in on demand rather than being "
     "resident. Interface art and small masks are cheaper resident.",
     {},
     0.0,
     0.0},
};

constexpr std::string_view kExtensions[] = {".tga", ".png", ".jpg", ".jpeg"};
constexpr assets::AssetKind kProduces[] = {assets::AssetKind::Texture};

/// The payload's own header: sixteen bytes and the mip count, then the levels. Little-endian, like
/// every other format this engine writes.
[[nodiscard]] Status write_payload(const CookedTexture& header, Span<const u8> levels,
                                   Array<u8>& out) noexcept {
    if (Status reserved = out.reserve(out.size() + 20 + levels.size()); !reserved) {
        return reserved;
    }
    put_u32(out, CookedTexture::kVersion);
    put_u16(out, static_cast<u16>(header.format));
    (void)out.push_back(header.encoded ? 1U : 0U);
    (void)out.push_back(header.srgb ? 1U : 0U);
    put_u32(out, header.width);
    put_u32(out, header.height);
    put_u32(out, header.mip_count);
    return out.append(levels);
}

}  // namespace

Status cook_texture(ImageData image, const TextureCook& cook, Array<u8>& out) noexcept {
    // Halve until the longest edge fits the platform's budget.
    while (cook.max_edge != 0 && (image.width > cook.max_edge || image.height > cook.max_edge)) {
        Expected<ImageData, Error> smaller = downsample(image, cook.srgb);
        if (!smaller) {
            return make_unexpected(smaller.error());
        }
        image = std::move(smaller.value());
    }

    CookedTexture header;
    header.format = cook.format;
    header.width = image.width;
    header.height = image.height;
    header.srgb = cook.srgb;
    // WRITTEN FROM WHAT THE ENCODER CAN ACTUALLY PRODUCE, and from nothing else. M11.c task 6.1b
    // brought BC7, BC5 and BC4 into the tree; BC6H and ASTC are still named by `select_format` and
    // produced by nobody, and for those two this stays false and the payload stays uncompressed —
    // which is the arrangement texture.h has described since M5 and is now true of two formats
    // rather than of all six.
    header.encoded = can_encode(cook.format);

    Array<u8> levels;
    if (cook.mips) {
        Expected<u32, Error> mips =
            generate_mips(image, cook.srgb, cook.preserve_alpha_coverage, levels);
        if (!mips) {
            return make_unexpected(mips.error());
        }
        header.mip_count = mips.value();
    } else {
        if (Status appended = levels.append(image.pixels.span()); !appended) {
            return appended;
        }
        header.mip_count = 1;
    }

    if (header.encoded) {
        Array<u8> blocks;
        if (Status encoded =
                encode_mip_chain(levels.span(), header.width, header.height, header.mip_count,
                                 image.channels, cook.format, blocks);
            !encoded) {
            return encoded;
        }
        levels = std::move(blocks);
    }
    return write_payload(header, levels.span(), out);
}

PlatformFamily platform_family_of(std::string_view variant) noexcept {
    return variant.starts_with("mobile") ? PlatformFamily::Mobile : PlatformFamily::Desktop;
}

TextureFormat select_format(TextureUsage usage, bool has_alpha, PlatformFamily platform) noexcept {
    if (platform == PlatformFamily::Mobile) {
        switch (usage) {
            // ASTC 4x4 for anything whose detail matters, 6x6 for data whose error budget is
            // wider. Colour and a normal map take the same format for different reasons — one needs
            // the chroma and the other the precision — and they are one case here rather than two
            // because a switch with two identical arms is a switch a reader has to check twice.
            case TextureUsage::Colour:
            case TextureUsage::NormalMap:
                return TextureFormat::ASTC_4x4;
            case TextureUsage::Data:
                return TextureFormat::ASTC_6x6;
            case TextureUsage::Hdr:
                return TextureFormat::RGBA16F;
            // Interface art is never block compressed: it is read at one-to-one scale where a
            // block artefact is a visible seam rather than an imperceptible error.
            case TextureUsage::UserInterface:
                return TextureFormat::RGBA8;
        }
        return TextureFormat::RGBA8;
    }
    switch (usage) {
        case TextureUsage::Colour:
            return TextureFormat::BC7;
        // BC5 stores two channels at full quality, which is exactly a tangent-space normal: Z is
        // reconstructed in the shader from X and Y, so storing it would cost a third of the budget
        // for a value the shader already knows.
        case TextureUsage::NormalMap:
            return TextureFormat::BC5;
        case TextureUsage::Data:
            return has_alpha ? TextureFormat::BC7 : TextureFormat::BC4;
        case TextureUsage::Hdr:
            return TextureFormat::BC6H;
        case TextureUsage::UserInterface:
            return TextureFormat::RGBA8;
    }
    return TextureFormat::RGBA8;
}

// --- The importer --------------------------------------------------------------------------------

OptionsSchema texture_options() noexcept {
    return OptionsSchema(Span<const OptionSpec>(kTextureOptions));
}

ImporterInfo TextureImporter::info() const noexcept {
    ImporterInfo info;
    info.name = "texture";
    // Moved whenever the output changes for the same input. It is part of every key this importer
    // produces, which is what makes a bump re-cook every texture in the project.
    info.version = 1;
    info.extensions = Span<const std::string_view>(kExtensions);
    info.produces = Span<const assets::AssetKind>(kProduces);
    info.description =
        "Imports an image into a cooked texture: format chosen from its declared usage and the "
        "target platform, a mip chain generated in the right colour space, and the usual "
        "mis-taggings reported.";
    return info;
}

OptionsSchema TextureImporter::schema() const noexcept {
    return texture_options();
}

Status TextureImporter::import(const ImportRequest& request, ImportResult& out) noexcept {
    const OptionsSchema options = schema();

    Expected<OptionValue, Error> usage_option = request.option(options, "usage");
    if (!usage_option) {
        return make_unexpected(usage_option.error());
    }
    Expected<TextureUsage, Error> usage = texture_usage_from_name(usage_option.value().as_text());
    if (!usage) {
        return make_unexpected(usage.error());
    }

    Expected<OptionValue, Error> srgb_option = request.option(options, "srgb");
    Expected<OptionValue, Error> max_option = request.option(options, "max-resolution");
    Expected<OptionValue, Error> mips_option = request.option(options, "generate-mips");
    Expected<OptionValue, Error> coverage_option =
        request.option(options, "preserve-alpha-coverage");
    Expected<OptionValue, Error> convention_option = request.option(options, "normal-convention");
    if (!srgb_option || !max_option || !mips_option || !coverage_option || !convention_option) {
        return fail(ErrorCode::Internal,
                    "the texture importer's own option schema is inconsistent");
    }

    Expected<ImageData, Error> decoded = decode_image(request.bytes, request.source.extension());
    if (!decoded) {
        // A source this build cannot read is a diagnostic on the asset, not a failure of the run: a
        // project with one unreadable texture must still cook.
        if (Status reported = out.report(ImportSeverity::Error, "unreadable-source",
                                         decoded.error().message, request.source.view());
            !reported) {
            return reported;
        }
        return ok();
    }
    ImageData image = std::move(decoded.value());

    const bool srgb_flag = srgb_option.value().as_bool();
    const bool has_alpha = image.has_meaningful_alpha();

    // --- The mistake detector. Each of these is a real defect that is invisible until it is
    // expensive, and each names the option that would fix it.
    if (usage.value() == TextureUsage::NormalMap && srgb_flag) {
        if (Status reported = out.report(
                ImportSeverity::Warning, "srgb-normal-map",
                "a normal map declared sRGB: its values are directions, not colours, and the "
                "curve bends them. Set srgb = false.",
                request.source.view());
            !reported) {
            return reported;
        }
    }
    if (usage.value() == TextureUsage::Data && srgb_flag) {
        if (Status reported = out.report(
                ImportSeverity::Warning, "srgb-data-texture",
                "a roughness, metalness or mask texture declared sRGB: the curve bends its "
                "midtones and an artist will compensate by authoring a wrong texture. Set "
                "srgb = false.",
                request.source.view());
            !reported) {
            return reported;
        }
    }
    if ((usage.value() == TextureUsage::Colour || usage.value() == TextureUsage::UserInterface) &&
        !srgb_flag) {
        if (Status reported =
                out.report(ImportSeverity::Warning, "linear-colour-texture",
                           "a colour texture declared linear: it will be washed out. Set "
                           "srgb = true unless it was authored in linear space deliberately.",
                           request.source.view());
            !reported) {
            return reported;
        }
    }
    if (image.channels == 4 && !has_alpha) {
        if (Status reported = out.report(
                ImportSeverity::Warning, "unnecessary-alpha",
                "every alpha value is opaque, so the fourth channel is a third more memory for "
                "nothing. Export without alpha, or set alpha = opaque.",
                request.source.view());
            !reported) {
            return reported;
        }
    }

    const PlatformFamily platform = platform_family_of(request.variant.view());
    const TextureFormat format = select_format(usage.value(), has_alpha, platform);
    if (is_block_compressed(format) && ((image.width % 4) != 0 || (image.height % 4) != 0)) {
        if (Status reported = out.report(
                ImportSeverity::Warning, "block-size-mismatch",
                "a block-compressed format needs dimensions that are multiples of four; the edge "
                "will be padded, which shows as a seam when the texture tiles.",
                request.source.view());
            !reported) {
            return reported;
        }
    }

    // A DirectX-orientation normal map has its green channel inverted. Converting the TEXTURE
    // rather than the mesh's tangents is deliberate — see the convention note in mesh.h — because a
    // per-mesh fix leaves the two disagreeing for any material shared between meshes.
    if (usage.value() == TextureUsage::NormalMap &&
        convention_option.value().as_text() == "directx" && image.channels >= 2) {
        const usize pixel_count = static_cast<usize>(image.width) * image.height;
        for (usize index = 0; index < pixel_count; ++index) {
            u8& green = image.pixels[(index * image.channels) + 1];
            green = static_cast<u8>(255U - green);
        }
    }

    Array<u8> payload;
    TextureCook cook;
    cook.format = format;
    cook.srgb = srgb_flag;
    cook.mips = mips_option.value().as_bool();
    cook.preserve_alpha_coverage = coverage_option.value().as_bool();
    // Interface art is exempt from the platform's budget: it is drawn at a fixed size and resizing
    // it is a visible softening rather than a saving.
    cook.max_edge = usage.value() == TextureUsage::UserInterface
                        ? 0U
                        : static_cast<u32>(max_option.value().as_int());
    if (Status cooked = cook_texture(std::move(image), cook, payload); !cooked) {
        return cooked;
    }
    return out.add(assets::AssetKind::Texture, "texture", std::move(payload), true);
}

}  // namespace cy::import
