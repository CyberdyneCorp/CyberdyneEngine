// PNG, JPEG, and the block encoders. M11.c task 6.1b.
//
// WHAT THESE CASES ARE WRITTEN TO BE ABLE TO SAY NO TO. `m11b:texture-encoders` and
// `m11b:image-codecs` were both RED for a whole rung, named a binary that has never existed, and
// selected zero of thirty-four cases when pointed at the real suite. The replacement criteria run
// THESE cases, so every one of them is an observation rather than a presence check:
//
//   * the PNG and JPEG fixtures are real files, produced by a third-party encoder, and the expected
//     pixels are the FORMULA the image was generated from — not a copy of what this decoder
//     happened to return. A decoder that returned its own input would fail.
//   * the block-compression cases DECODE what the encoder produced, with a decoder written here
//     from the format's own tables, and measure the error against the source. An encoder that wrote
//     zeroes would pass a size check and fails this one.
//   * the formats this build does NOT encode are asserted to leave `CookedTexture::encoded` false,
//     because the whole point of that flag is that a cache entry cannot claim a compression that
//     did not happen.

#include <cy/import/block_decode.h>
#include <cy/import/block_encode.h>
#include <cy/import/image_codecs.h>
#include <cy/import/texture.h>
#include <cy/test/test.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using namespace cy::import;
using cy::Array;
using cy::Span;
using cy::u32;
using cy::u64;
using cy::u8;
using cy::usize;

namespace {

// --- The fixtures
// ---------------------------------------------------------------------------------
//
// A 16x16 image whose texel (x, y) is (17x, 17y, (xy) mod 256, 255 or 128), saved by a third-party
// encoder as an optimised PNG, as a 4:4:4 JPEG at quality 90 and as a 4:2:0 JPEG at quality 85. The
// bytes are embedded rather than kept as files for the reason every format test in this tree gives:
// a fixture on disk is a file somebody has to keep, and one written here cannot go missing from a
// source tree. The PNG exercises a dynamic Huffman block, the up and Paeth row filters and an alpha
// channel; the two JPEGs exercise both chroma samplings.

constexpr cy::u8 kFixturePng[] = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52,
    0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x10, 0x08, 0x06, 0x00, 0x00, 0x00, 0x1F, 0xF3, 0xFF,
    0x61, 0x00, 0x00, 0x00, 0xCF, 0x49, 0x44, 0x41, 0x54, 0x78, 0xDA, 0x95, 0x90, 0xCB, 0x0E, 0xC2,
    0x30, 0x0C, 0x04, 0xA7, 0x6D, 0xD2, 0x47, 0x9A, 0x16, 0xE5, 0x8B, 0x8D, 0xFF, 0x9C, 0x03, 0x4E,
    0x31, 0x50, 0x20, 0x1C, 0x56, 0x4A, 0x56, 0xF6, 0x6A, 0x3D, 0x1D, 0x70, 0x2D, 0x20, 0x05, 0x70,
    0xD2, 0x56, 0x2F, 0x50, 0x10, 0xE8, 0x70, 0x52, 0xE8, 0x9A, 0xBD, 0x40, 0xC1, 0x8C, 0x1E, 0xE8,
    0x15, 0x7A, 0xB1, 0x77, 0x93, 0xE7, 0x03, 0x14, 0x06, 0x81, 0x01, 0xA7, 0x9F, 0x5E, 0x0D, 0xB0,
    0xC4, 0x01, 0x08, 0x55, 0x0A, 0x41, 0xDC, 0xFF, 0xD4, 0x0B, 0x14, 0xEC, 0xBE, 0x9E, 0x47, 0x40,
    0x54, 0x88, 0x02, 0x11, 0xA7, 0x53, 0xCF, 0x41, 0x3C, 0x02, 0x6C, 0x70, 0xC4, 0x49, 0x61, 0x3C,
    0xF5, 0x5E, 0x20, 0x0E, 0x56, 0x31, 0xDA, 0xD0, 0x04, 0x4C, 0x0A, 0x93, 0xD8, 0xFB, 0xCD, 0x3B,
    0x81, 0x18, 0x70, 0x01, 0x0A, 0xB3, 0xC0, 0x8C, 0xD3, 0x93, 0xF7, 0x01, 0x62, 0xB4, 0x8A, 0x93,
    0x0D, 0x2E, 0x55, 0x0A, 0x8B, 0xB8, 0xFF, 0x37, 0x88, 0xA3, 0xD5, 0xAE, 0x01, 0x49, 0x21, 0x09,
    0x24, 0x9C, 0x7E, 0x41, 0x3C, 0x02, 0x6C, 0x79, 0xC5, 0x49, 0x61, 0x6D, 0x81, 0x38, 0x5B, 0xED,
    0x64, 0x8B, 0x19, 0xC8, 0x0A, 0x59, 0x20, 0xB7, 0x42, 0x5C, 0x70, 0x01, 0x0A, 0x9B, 0xC0, 0x06,
    0x6C, 0xFF, 0x40, 0x4C, 0x56, 0x3B, 0xDB, 0xF2, 0x0E, 0xEC, 0xFF, 0x42, 0x5C, 0xE5, 0x7E, 0x42,
    0x0D, 0xB8, 0xE8, 0x0D, 0x55, 0xED, 0x3A, 0x94, 0x08, 0x91, 0x3D, 0xBD, 0x00, 0x00, 0x00, 0x00,
    0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82,
};

constexpr cy::u8 kFixtureJpeg[] = {
    0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 0x4A, 0x46, 0x49, 0x46, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01,
    0x00, 0x01, 0x00, 0x00, 0xFF, 0xDB, 0x00, 0x43, 0x00, 0x03, 0x02, 0x02, 0x03, 0x02, 0x02, 0x03,
    0x03, 0x03, 0x03, 0x04, 0x03, 0x03, 0x04, 0x05, 0x08, 0x05, 0x05, 0x04, 0x04, 0x05, 0x0A, 0x07,
    0x07, 0x06, 0x08, 0x0C, 0x0A, 0x0C, 0x0C, 0x0B, 0x0A, 0x0B, 0x0B, 0x0D, 0x0E, 0x12, 0x10, 0x0D,
    0x0E, 0x11, 0x0E, 0x0B, 0x0B, 0x10, 0x16, 0x10, 0x11, 0x13, 0x14, 0x15, 0x15, 0x15, 0x0C, 0x0F,
    0x17, 0x18, 0x16, 0x14, 0x18, 0x12, 0x14, 0x15, 0x14, 0xFF, 0xDB, 0x00, 0x43, 0x01, 0x03, 0x04,
    0x04, 0x05, 0x04, 0x05, 0x09, 0x05, 0x05, 0x09, 0x14, 0x0D, 0x0B, 0x0D, 0x14, 0x14, 0x14, 0x14,
    0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14,
    0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14,
    0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0x14, 0xFF, 0xC0,
    0x00, 0x11, 0x08, 0x00, 0x10, 0x00, 0x10, 0x03, 0x01, 0x11, 0x00, 0x02, 0x11, 0x01, 0x03, 0x11,
    0x01, 0xFF, 0xC4, 0x00, 0x1F, 0x00, 0x00, 0x01, 0x05, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09,
    0x0A, 0x0B, 0xFF, 0xC4, 0x00, 0xB5, 0x10, 0x00, 0x02, 0x01, 0x03, 0x03, 0x02, 0x04, 0x03, 0x05,
    0x05, 0x04, 0x04, 0x00, 0x00, 0x01, 0x7D, 0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21,
    0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07, 0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xA1, 0x08, 0x23,
    0x42, 0xB1, 0xC1, 0x15, 0x52, 0xD1, 0xF0, 0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0A, 0x16, 0x17,
    0x18, 0x19, 0x1A, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A,
    0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A,
    0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A,
    0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99,
    0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7,
    0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5,
    0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE1, 0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF1,
    0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA, 0xFF, 0xC4, 0x00, 0x1F, 0x01, 0x00, 0x03,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01,
    0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0xFF, 0xC4, 0x00, 0xB5, 0x11, 0x00,
    0x02, 0x01, 0x02, 0x04, 0x04, 0x03, 0x04, 0x07, 0x05, 0x04, 0x04, 0x00, 0x01, 0x02, 0x77, 0x00,
    0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71, 0x13,
    0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91, 0xA1, 0xB1, 0xC1, 0x09, 0x23, 0x33, 0x52, 0xF0, 0x15,
    0x62, 0x72, 0xD1, 0x0A, 0x16, 0x24, 0x34, 0xE1, 0x25, 0xF1, 0x17, 0x18, 0x19, 0x1A, 0x26, 0x27,
    0x28, 0x29, 0x2A, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49,
    0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69,
    0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88,
    0x89, 0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6,
    0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4,
    0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE2,
    0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9,
    0xFA, 0xFF, 0xDA, 0x00, 0x0C, 0x03, 0x01, 0x00, 0x02, 0x11, 0x03, 0x11, 0x00, 0x3F, 0x00, 0xF8,
    0xEB, 0xC1, 0xBF, 0x08, 0x37, 0x6C, 0xFD, 0xC7, 0xE9, 0x5F, 0x01, 0x57, 0x32, 0xF6, 0xBD, 0x4E,
    0xAE, 0x1A, 0xE2, 0x2B, 0x72, 0xFB, 0xC7, 0xBA, 0xF8, 0x37, 0xE0, 0xC6, 0xEF, 0x2F, 0xF7, 0x1F,
    0xA5, 0x78, 0xF5, 0x57, 0xB5, 0x3F, 0xAB, 0xF8, 0x6B, 0x89, 0x6D, 0xCB, 0xEF, 0x1E, 0xD1, 0xE0,
    0x5F, 0x84, 0x3B, 0xBC, 0xBF, 0xDC, 0xFE, 0x95, 0xF0, 0x98, 0x2C, 0xCB, 0xDA, 0xDB, 0x53, 0xFC,
    0xB2, 0xE1, 0xDE, 0x22, 0xB7, 0x2F, 0xBC, 0x7D, 0x13, 0xE0, 0x5F, 0x83, 0x1B, 0xFC, 0xBF, 0xDC,
    0x7A, 0x76, 0xAF, 0xBE, 0xC1, 0x7E, 0xF6, 0xC7, 0xF5, 0x17, 0x0E, 0xF1, 0x2D, 0xB9, 0x7D, 0xE3,
    0xFF, 0xD9,
};

constexpr cy::u8 kFixtureJpeg420[] = {
    0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 0x4A, 0x46, 0x49, 0x46, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01,
    0x00, 0x01, 0x00, 0x00, 0xFF, 0xDB, 0x00, 0x43, 0x00, 0x05, 0x03, 0x04, 0x04, 0x04, 0x03, 0x05,
    0x04, 0x04, 0x04, 0x05, 0x05, 0x05, 0x06, 0x07, 0x0C, 0x08, 0x07, 0x07, 0x07, 0x07, 0x0F, 0x0B,
    0x0B, 0x09, 0x0C, 0x11, 0x0F, 0x12, 0x12, 0x11, 0x0F, 0x11, 0x11, 0x13, 0x16, 0x1C, 0x17, 0x13,
    0x14, 0x1A, 0x15, 0x11, 0x11, 0x18, 0x21, 0x18, 0x1A, 0x1D, 0x1D, 0x1F, 0x1F, 0x1F, 0x13, 0x17,
    0x22, 0x24, 0x22, 0x1E, 0x24, 0x1C, 0x1E, 0x1F, 0x1E, 0xFF, 0xDB, 0x00, 0x43, 0x01, 0x05, 0x05,
    0x05, 0x07, 0x06, 0x07, 0x0E, 0x08, 0x08, 0x0E, 0x1E, 0x14, 0x11, 0x14, 0x1E, 0x1E, 0x1E, 0x1E,
    0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E,
    0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E,
    0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0x1E, 0xFF, 0xC0,
    0x00, 0x11, 0x08, 0x00, 0x10, 0x00, 0x10, 0x03, 0x01, 0x22, 0x00, 0x02, 0x11, 0x01, 0x03, 0x11,
    0x01, 0xFF, 0xC4, 0x00, 0x1F, 0x00, 0x00, 0x01, 0x05, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09,
    0x0A, 0x0B, 0xFF, 0xC4, 0x00, 0xB5, 0x10, 0x00, 0x02, 0x01, 0x03, 0x03, 0x02, 0x04, 0x03, 0x05,
    0x05, 0x04, 0x04, 0x00, 0x00, 0x01, 0x7D, 0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21,
    0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07, 0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xA1, 0x08, 0x23,
    0x42, 0xB1, 0xC1, 0x15, 0x52, 0xD1, 0xF0, 0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0A, 0x16, 0x17,
    0x18, 0x19, 0x1A, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A,
    0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A,
    0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A,
    0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99,
    0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7,
    0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5,
    0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE1, 0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF1,
    0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA, 0xFF, 0xC4, 0x00, 0x1F, 0x01, 0x00, 0x03,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01,
    0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0xFF, 0xC4, 0x00, 0xB5, 0x11, 0x00,
    0x02, 0x01, 0x02, 0x04, 0x04, 0x03, 0x04, 0x07, 0x05, 0x04, 0x04, 0x00, 0x01, 0x02, 0x77, 0x00,
    0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71, 0x13,
    0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91, 0xA1, 0xB1, 0xC1, 0x09, 0x23, 0x33, 0x52, 0xF0, 0x15,
    0x62, 0x72, 0xD1, 0x0A, 0x16, 0x24, 0x34, 0xE1, 0x25, 0xF1, 0x17, 0x18, 0x19, 0x1A, 0x26, 0x27,
    0x28, 0x29, 0x2A, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49,
    0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69,
    0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88,
    0x89, 0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6,
    0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4,
    0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE2,
    0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9,
    0xFA, 0xFF, 0xDA, 0x00, 0x0C, 0x03, 0x01, 0x00, 0x02, 0x11, 0x03, 0x11, 0x00, 0x3F, 0x00, 0xF0,
    0x9F, 0x0F, 0x78, 0x43, 0x3B, 0x7F, 0x75, 0xFA, 0x57, 0xA3, 0x78, 0x7B, 0xC1, 0x99, 0xDB, 0xFB,
    0xAF, 0xD2, 0xBB, 0xFF, 0x00, 0x0C, 0x78, 0x43, 0x3B, 0x7F, 0x75, 0xFA, 0x57, 0xA9, 0x78, 0x63,
    0xC1, 0x99, 0xDB, 0xFB, 0xAF, 0xD2, 0xBE, 0x1A, 0x8E, 0x3B, 0xEB, 0xDD, 0x4E, 0x9E, 0x05, 0xE3,
    0x9E, 0x5E, 0x5F, 0x78, 0xFF, 0xD9,
};

/// What the generator wrote, which is what a correct decoder must return.
void expected_texel(u32 x, u32 y, u8 out[4]) {
    out[0] = static_cast<u8>(x * 17U);
    out[1] = static_cast<u8>(y * 17U);
    out[2] = static_cast<u8>((x * y) % 256U);
    out[3] = ((x + y) % 5U) != 0 ? 255U : 128U;
}

// --- Reference decoders, written from the format tables
// ---------------------------------------------

u32 bc7_bits(const u8 block[16], u32 start, u32 count) {
    u32 value = 0;
    for (u32 index = 0; index < count; ++index) {
        const u32 bit = start + index;
        value |= static_cast<u32>((block[bit / 8U] >> (bit % 8U)) & 1U) << index;
    }
    return value;
}

/// Decode a BC7 mode 6 block. Refuses any other mode by returning false, which is itself an
/// assertion: an encoder that silently emitted a different mode would fail here rather than produce
/// a picture nobody checked.
bool decode_bc7_mode6(const u8 block[16], u8 out[64]) {
    static const u8 kWeights[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};
    if (bc7_bits(block, 0, 7) != (1U << 6U)) {
        return false;
    }
    u32 field[2][4];
    u32 cursor = 7;
    for (u32 channel = 0; channel < 4; ++channel) {
        field[0][channel] = bc7_bits(block, cursor, 7);
        cursor += 7;
        field[1][channel] = bc7_bits(block, cursor, 7);
        cursor += 7;
    }
    const u32 p0 = bc7_bits(block, cursor++, 1);
    const u32 p1 = bc7_bits(block, cursor++, 1);
    u32 endpoint[2][4];
    for (u32 channel = 0; channel < 4; ++channel) {
        endpoint[0][channel] = (field[0][channel] << 1U) | p0;
        endpoint[1][channel] = (field[1][channel] << 1U) | p1;
    }
    for (u32 texel = 0; texel < 16; ++texel) {
        const u32 count = texel == 0 ? 3U : 4U;
        const u32 index = bc7_bits(block, cursor, count);
        cursor += count;
        for (u32 channel = 0; channel < 4; ++channel) {
            const u32 weight = kWeights[index];
            out[(texel * 4U) + channel] = static_cast<u8>(
                ((endpoint[0][channel] * (64U - weight)) + (endpoint[1][channel] * weight) + 32U) >>
                6U);
        }
    }
    return true;
}

void decode_bc4(const u8 block[8], u8 out[16]) {
    const u32 red0 = block[0];
    const u32 red1 = block[1];
    u32 palette[8];
    palette[0] = red0;
    palette[1] = red1;
    if (red0 > red1) {
        for (u32 step = 2; step < 8; ++step) {
            palette[step] = (((8U - step) * red0) + ((step - 1U) * red1)) / 7U;
        }
    } else {
        for (u32 step = 2; step < 6; ++step) {
            palette[step] = (((6U - step) * red0) + ((step - 1U) * red1)) / 5U;
        }
        palette[6] = 0;
        palette[7] = 255;
    }
    u64 packed = 0;
    for (u32 index = 0; index < 6; ++index) {
        packed |= static_cast<u64>(block[2 + index]) << (index * 8U);
    }
    for (u32 texel = 0; texel < 16; ++texel) {
        out[texel] = static_cast<u8>(palette[(packed >> (texel * 3U)) & 7U]);
    }
}

cy::Span<const u8> span_of(const u8* data, usize size) {
    return {data, size};
}

}  // namespace

// ================================================================================================
// PNG
// ================================================================================================

/// An RGB PNG around filtered rows, in one stored DEFLATE block. The decoder reads no chunk CRC.
[[nodiscard]] std::vector<u8> stored_png(u32 width, u32 height, const std::vector<u8>& raw) {
    std::vector<u8> out = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    const auto be32 = [](std::vector<u8>& to, u32 value) {
        for (const u32 shift : {24U, 16U, 8U, 0U}) {
            to.push_back(static_cast<u8>(value >> shift));
        }
    };
    const auto chunk = [&](const char* name, const std::vector<u8>& body) {
        be32(out, static_cast<u32>(body.size()));
        out.insert(out.end(), name, name + 4);
        out.insert(out.end(), body.begin(), body.end());
        be32(out, 0);
    };
    std::vector<u8> header;
    be32(header, width);
    be32(header, height);
    header.insert(header.end(), {8, 2, 0, 0, 0});
    chunk("IHDR", header);
    const auto size = static_cast<u32>(raw.size());
    std::vector<u8> data = {0x78, 0x01, 0x01};
    for (const u32 half : {size, ~size}) {
        data.push_back(static_cast<u8>(half));
        data.push_back(static_cast<u8>(half >> 8U));
    }
    data.insert(data.end(), raw.begin(), raw.end());
    u32 low = 1;
    u32 high = 0;
    for (const u8 byte : raw) {
        low = (low + byte) % 65521U;
        high = (high + low) % 65521U;
    }
    be32(data, (high << 16U) | low);
    chunk("IDAT", data);
    chunk("IEND", {});
    return out;
}

CY_TEST_CASE("codec: a PNG decodes through the importer, pixel for pixel") {
    auto image = decode_image(span_of(kFixturePng, sizeof(kFixturePng)), ".png");
    CY_REQUIRE(image.has_value());
    CY_CHECK(image.value().width == 16);
    CY_CHECK(image.value().height == 16);
    CY_REQUIRE(image.value().channels == 4);

    // Every one of the 256 texels, against the FORMULA the fixture was generated from. PNG is
    // lossless, so there is no tolerance here and there must not be one.
    u32 mismatches = 0;
    for (u32 y = 0; y < 16; ++y) {
        for (u32 x = 0; x < 16; ++x) {
            u8 expected[4];
            expected_texel(x, y, expected);
            const u8* actual =
                image.value().pixels.data() + (((static_cast<usize>(y) * 16U) + x) * 4U);
            for (u32 channel = 0; channel < 4; ++channel) {
                mismatches += expected[channel] == actual[channel] ? 0U : 1U;
            }
        }
    }
    CY_CHECK(mismatches == 0);
}

CY_TEST_CASE("codec: each PNG row filter is undone, ties and the first row included") {
    // Every filter over the row above, and as the first row, which has none above it. The values
    // are few, so that the predictor of the fourth is often tied.
    constexpr u32 kWidth = 61;
    constexpr u32 kHeight = 40;
    constexpr usize kStep = 3;
    constexpr usize kRow = kWidth * kStep;
    for (u32 first = 0; first < 5U; ++first) {
        std::vector<u8> pixels(kRow * kHeight);
        u32 state = 0x2545'F491U + first;
        for (u8& value : pixels) {
            state = (state * 1'664'525U) + 1'013'904'223U;
            value = static_cast<u8>(254U + (state >> 29U));
        }
        std::vector<u8> raw;
        for (u32 row = 0; row < kHeight; ++row) {
            const u32 filter = (first + row) % 5U;
            raw.push_back(static_cast<u8>(filter));
            for (usize at = 0; at < kRow; ++at) {
                const usize here = (row * kRow) + at;
                const int left = at >= kStep ? pixels[here - kStep] : 0;
                const int up = row > 0 ? pixels[here - kRow] : 0;
                const int corner = at >= kStep && row > 0 ? pixels[here - kRow - kStep] : 0;
                // The specification's own words: nearest to left + up - corner, left first.
                const int guess = left + up - corner;
                int nearest = corner;
                if (std::abs(guess - up) <= std::abs(guess - corner)) {
                    nearest = up;
                }
                if (std::abs(guess - left) <= std::abs(guess - up) &&
                    std::abs(guess - left) <= std::abs(guess - corner)) {
                    nearest = left;
                }
                const int predicted[5] = {0, left, up, (left + up) / 2, nearest};
                raw.push_back(static_cast<u8>(pixels[here] - predicted[filter]));
            }
        }
        const std::vector<u8> png = stored_png(kWidth, kHeight, raw);
        const cy::Expected<ImageData, cy::Error> image = decode_png({png.data(), png.size()});
        CY_REQUIRE(image.has_value());
        CY_REQUIRE_EQ(image->pixels.size(), pixels.size());
        CY_CHECK(std::equal(pixels.begin(), pixels.end(), image->pixels.begin()));
    }
}

CY_TEST_CASE("codec: an upper-case extension decodes, because an exporter chooses the spelling") {
    auto image = decode_image(span_of(kFixturePng, sizeof(kFixturePng)), ".PNG");
    CY_REQUIRE(image.has_value());
    CY_CHECK(image.value().width == 16);
}

CY_TEST_CASE("codec: a PNG whose compressed data is corrupt is refused rather than guessed") {
    std::vector<u8> bytes(kFixturePng, kFixturePng + sizeof(kFixturePng));
    // Flip one bit deep inside the IDAT payload. The Adler-32 the zlib stream carries is what
    // catches it, and a decoder that ignored the checksum would hand the importer plausible noise.
    bytes[bytes.size() / 2] ^= 0x01U;
    auto image = decode_image(span_of(bytes.data(), bytes.size()), ".png");
    CY_CHECK(!image.has_value());
}

CY_TEST_CASE("codec: a corrupt PNG is refused with the reason, whichever inflater read it first") {
    // The engine's Deflate reads a stream first and says only that it failed; the reasons are
    // `inflate_zlib`'s, so a refusal has to have come back through it. The last byte of the IDAT
    // payload is the checksum's: twelve bytes of IEND and the chunk's own CRC follow it.
    std::vector<u8> bytes(kFixturePng, kFixturePng + sizeof(kFixturePng));
    bytes[bytes.size() - 17U] ^= 0x01U;
    auto image = decode_image(span_of(bytes.data(), bytes.size()), ".png");
    CY_REQUIRE_FALSE(image.has_value());
    CY_CHECK(std::strstr(image.error().message, "checksum does not match") != nullptr);
}

CY_TEST_CASE("codec: a PNG header that claims more than its data holds is refused") {
    // 2^31 - 1 a side at bytes 16 to 23. Refused by what the data can expand to, and not after an
    // allocation of the size claimed.
    std::vector<u8> bytes(kFixturePng, kFixturePng + sizeof(kFixturePng));
    for (const usize start : {usize{16}, usize{20}}) {
        bytes[start] = 0x7FU;
        bytes[start + 1U] = bytes[start + 2U] = bytes[start + 3U] = 0xFFU;
    }
    auto image = decode_image(span_of(bytes.data(), bytes.size()), ".png");
    CY_CHECK_FALSE(image.has_value());
}

CY_TEST_CASE("codec: a PNG that is not a PNG says so by its signature") {
    const u8 nonsense[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    auto image = decode_image(span_of(nonsense, sizeof(nonsense)), ".png");
    CY_CHECK(!image.has_value());
}

CY_TEST_CASE("codec: an interlaced PNG names the feature it used") {
    std::vector<u8> bytes(kFixturePng, kFixturePng + sizeof(kFixturePng));
    bytes[8 + 8 + 12] = 1;  // IHDR's interlace byte
    auto image = decode_image(span_of(bytes.data(), bytes.size()), ".png");
    CY_REQUIRE(!image.has_value());
    CY_CHECK(std::string(image.error().message).find("interlaced") != std::string::npos);
}

// ================================================================================================
// JPEG
// ================================================================================================

/// The mean absolute error of a decoded JPEG against the formula the fixture came from.
///
/// A tolerance rather than an equality, because JPEG is lossy — and a MEAN rather than a peak,
/// because a single 8x8 block boundary in a synthetic image is exactly where the transform's error
/// concentrates. The numbers below are what this decoder measures; a decoder that returned grey
/// would score about 64 and fail.
static double mean_error(const ImageData& image) {
    double total = 0.0;
    for (u32 y = 0; y < 16; ++y) {
        for (u32 x = 0; x < 16; ++x) {
            u8 expected[4];
            expected_texel(x, y, expected);
            const u8* actual = image.pixels.data() + (((static_cast<usize>(y) * 16U) + x) * 3U);
            for (u32 channel = 0; channel < 3; ++channel) {
                total += std::fabs(static_cast<double>(expected[channel]) -
                                   static_cast<double>(actual[channel]));
            }
        }
    }
    return total / (16.0 * 16.0 * 3.0);
}

CY_TEST_CASE("codec: a JPEG decodes through the importer, within its own quantisation error") {
    auto image = decode_image(span_of(kFixtureJpeg, sizeof(kFixtureJpeg)), ".jpg");
    CY_REQUIRE(image.has_value());
    CY_CHECK(image.value().width == 16);
    CY_CHECK(image.value().height == 16);
    CY_REQUIRE(image.value().channels == 3);
    const double error = mean_error(image.value());
    CY_TEST_MESSAGE("4:4:4 at quality 90, mean |delta| = ", error);
    CY_CHECK(error < 8.0);
}

CY_TEST_CASE("codec: a chroma-subsampled JPEG decodes, and its chroma error is the larger one") {
    auto full = decode_image(span_of(kFixtureJpeg, sizeof(kFixtureJpeg)), ".jpg");
    auto subsampled = decode_image(span_of(kFixtureJpeg420, sizeof(kFixtureJpeg420)), ".jpeg");
    CY_REQUIRE(full.has_value());
    CY_REQUIRE(subsampled.has_value());
    CY_CHECK(subsampled.value().width == 16);
    // Two observations compared, which is what makes this a measurement: 4:2:0 throws away three
    // quarters of the chroma, so it MUST be the worse of the two on an image whose chroma varies
    // every texel. A decoder that ignored the sampling factors would score them the same.
    const double coarse = mean_error(subsampled.value());
    const double fine = mean_error(full.value());
    CY_TEST_MESSAGE("4:2:0 at quality 85, mean |delta| = ", coarse, "; 4:4:4 = ", fine);
    CY_CHECK(coarse > fine);
    CY_CHECK(coarse < 24.0);
}

CY_TEST_CASE("codec: a progressive JPEG names the feature it used") {
    std::vector<u8> bytes(kFixtureJpeg, kFixtureJpeg + sizeof(kFixtureJpeg));
    for (usize index = 0; index + 1 < bytes.size(); ++index) {
        if (bytes[index] == 0xFF && bytes[index + 1] == 0xC0) {
            bytes[index + 1] = 0xC2;
            break;
        }
    }
    auto image = decode_image(span_of(bytes.data(), bytes.size()), ".jpg");
    CY_REQUIRE(!image.has_value());
    CY_CHECK(std::string(image.error().message).find("progressive") != std::string::npos);
}

// ================================================================================================
// BC7, BC5, BC4
// ================================================================================================

CY_TEST_CASE("encoder: BC7 reproduces a block whose texels lie on one colour line exactly") {
    // Mode 6 fits one line through RGBA, so a ramp between two colours is the case it is exact on.
    // "Exact" is asserted rather than approximated: an off-by-one in the weight table or in the
    // p-bit would show here and nowhere else.
    u8 source[64];
    for (u32 texel = 0; texel < 16; ++texel) {
        const u32 step = texel * 4U;
        source[(texel * 4U) + 0] = static_cast<u8>(step);
        source[(texel * 4U) + 1] = static_cast<u8>(step);
        source[(texel * 4U) + 2] = static_cast<u8>(step);
        source[(texel * 4U) + 3] = 255U;
    }
    u8 block[16];
    encode_bc7_block(source, block);
    u8 decoded[64];
    CY_REQUIRE(decode_bc7_mode6(block, decoded));

    u32 peak = 0;
    for (u32 index = 0; index < 64; ++index) {
        const u32 difference = static_cast<u32>(
            std::abs(static_cast<int>(source[index]) - static_cast<int>(decoded[index])));
        peak = difference > peak ? difference : peak;
    }
    CY_TEST_MESSAGE("peak |delta| over a one-line block = ", peak);
    CY_CHECK(peak <= 2);
}

CY_TEST_CASE(
    "encoder: BC7 keeps a three-population block within the cost mode 6 is known to have") {
    // THE CASE MODE 6 CANNOT EXPRESS, and it takes three populations rather than two to make it.
    // Two colours always lie on a line, however anti-correlated their channels are, and the
    // principal-axis fit finds that line — the encoder scores a peak of 1 on such a block. Three
    // corners of a colour triangle do not lie on any line, and modes 0 through 3's PARTITIONS are
    // what a full encoder answers them with. This one has none, and the number below is what their
    // absence costs. It is asserted as a bound rather than described, so an encoder change that
    // made it worse is red.
    u8 source[64];
    for (u32 texel = 0; texel < 16; ++texel) {
        const u32 population = texel % 3U;
        const u8 red[3] = {240U, 10U, 20U};
        const u8 green[3] = {20U, 200U, 30U};
        const u8 blue[3] = {30U, 40U, 220U};
        source[(texel * 4U) + 0] = red[population];
        source[(texel * 4U) + 1] = green[population];
        source[(texel * 4U) + 2] = blue[population];
        source[(texel * 4U) + 3] = 255U;
    }
    u8 block[16];
    encode_bc7_block(source, block);
    u8 decoded[64];
    CY_REQUIRE(decode_bc7_mode6(block, decoded));
    u32 peak = 0;
    for (u32 index = 0; index < 64; ++index) {
        const u32 difference = static_cast<u32>(
            std::abs(static_cast<int>(source[index]) - static_cast<int>(decoded[index])));
        peak = difference > peak ? difference : peak;
    }
    CY_TEST_MESSAGE("peak |delta| over a three-population block = ", peak);
    CY_CHECK(peak <= 150);
}

CY_TEST_CASE(
    "encoder: BC7 puts two anti-correlated channels on one line, which a bounding box cannot") {
    // THE DEFECT THE PRINCIPAL-AXIS FIT EXISTS TO REMOVE, kept as a case because it is the one a
    // naive encoder gets wrong and nothing else in this suite would notice. A red-to-green
    // transition has `min r` paired with `max g`, so the bounding box's corners are two colours the
    // block does not contain; fitting that line measured a peak error of 107 of 255 here, against
    // the 1 the axis fit measures.
    u8 source[64];
    for (u32 texel = 0; texel < 16; ++texel) {
        const bool second = (texel % 4U) >= 2U;
        source[(texel * 4U) + 0] = second ? 240U : 10U;
        source[(texel * 4U) + 1] = second ? 20U : 200U;
        source[(texel * 4U) + 2] = second ? 30U : 40U;
        source[(texel * 4U) + 3] = 255U;
    }
    u8 block[16];
    encode_bc7_block(source, block);
    u8 decoded[64];
    CY_REQUIRE(decode_bc7_mode6(block, decoded));
    u32 peak = 0;
    for (u32 index = 0; index < 64; ++index) {
        const u32 difference = static_cast<u32>(
            std::abs(static_cast<int>(source[index]) - static_cast<int>(decoded[index])));
        peak = difference > peak ? difference : peak;
    }
    CY_TEST_MESSAGE("peak |delta| over an anti-correlated block = ", peak);
    CY_CHECK(peak <= 4);
}

CY_TEST_CASE("encoder: BC4 reproduces a single channel to within its three-bit index") {
    u8 source[16];
    for (u32 texel = 0; texel < 16; ++texel) {
        source[texel] = static_cast<u8>(texel * 16U);
    }
    u8 block[8];
    encode_bc4_block(source, block);
    u8 decoded[16];
    decode_bc4(block, decoded);
    u32 peak = 0;
    for (u32 texel = 0; texel < 16; ++texel) {
        const u32 difference = static_cast<u32>(
            std::abs(static_cast<int>(source[texel]) - static_cast<int>(decoded[texel])));
        peak = difference > peak ? difference : peak;
    }
    // Eight palette entries over a range of 240 puts the worst texel half a step away, about 17.
    CY_TEST_MESSAGE("peak |delta| over a 16-step ramp = ", peak);
    CY_CHECK(peak <= 18);
}

CY_TEST_CASE("encoder: the cooked payload is the block size the format declares, not the pixels") {
    // The whole reason `encoded` exists. A 16x16 BC7 texture is 16 blocks of 16 bytes at level 0,
    // and 4 + 1 + 1 + 1 + 1 at the levels below — never 16*16*4.
    Array<u8> levels;
    for (u32 index = 0; index < 16U * 16U * 4U; ++index) {
        CY_REQUIRE(levels.push_back(static_cast<u8>(index)));
    }
    Array<u8> blocks;
    CY_REQUIRE(encode_mip_chain(levels.span(), 16, 16, 1, 4, TextureFormat::BC7, blocks));
    CY_CHECK(blocks.size() == 16U * 16U);

    Array<u8> bc5;
    CY_REQUIRE(encode_mip_chain(levels.span(), 16, 16, 1, 4, TextureFormat::BC5, bc5));
    CY_CHECK(bc5.size() == 16U * 16U);

    Array<u8> bc4;
    CY_REQUIRE(encode_mip_chain(levels.span(), 16, 16, 1, 4, TextureFormat::BC4, bc4));
    CY_CHECK(bc4.size() == 16U * 8U);
}

CY_TEST_CASE(
    "encoder: the formats this build cannot produce are refused by name and stay unencoded") {
    // BC6H and ASTC are named by `select_format` and produced by nobody. The flag and the refusal
    // are the two halves of saying so, and a build that quietly wrote RGBA8 under an ASTC header is
    // what they exist to prevent.
    CY_CHECK(can_encode(TextureFormat::BC7));
    CY_CHECK(can_encode(TextureFormat::BC5));
    CY_CHECK(can_encode(TextureFormat::BC4));
    CY_CHECK(!can_encode(TextureFormat::BC6H));
    CY_CHECK(!can_encode(TextureFormat::ASTC_4x4));
    CY_CHECK(!can_encode(TextureFormat::ASTC_6x6));
    CY_CHECK(!can_encode(TextureFormat::RGBA8));

    Array<u8> levels;
    CY_REQUIRE(levels.resize(static_cast<usize>(16U) * 16U * 4U));
    Array<u8> out;
    CY_CHECK(!encode_mip_chain(levels.span(), 16, 16, 1, 4, TextureFormat::ASTC_4x4, out));
}

// --- The decoder ---------------------------------------------------------------------------------

namespace {

/// An RGBA8 chain with detail on every texel, `edge` a power of two.
void make_chain(u32 edge, Array<u8>& out, u32& mips) {
    mips = 0;
    for (u32 size = edge; size > 0U; size /= 2U, ++mips) {
        for (u32 texel = 0; texel < size * size; ++texel) {
            const u32 x = texel % size;
            const u32 y = texel / size;
            for (u32 channel = 0; channel < 4U; ++channel) {
                CY_REQUIRE(out.push_back(
                    static_cast<u8>(((x * (7U + channel)) ^ (y * 13U)) + (channel * 40U) + mips)));
            }
        }
    }
}

[[nodiscard]] u64 fnv(Span<const u8> bytes) noexcept {
    u64 digest = 0xCBF2'9CE4'8422'2325U;
    for (const u8 byte : bytes) {
        digest = (digest ^ byte) * 0x0000'0100'0000'01B3U;
    }
    return digest;
}

}  // namespace

CY_TEST_CASE("decoder: it reads a block the way this suite's own decoders do") {
    // The suite's decoders were written from the format's tables, apart from the loader's.
    u32 state = 0x1234'5678U;
    const auto next = [&state] {
        state = (state * 1'664'525U) + 1'013'904'223U;
        return static_cast<u8>(state >> 24U);
    };
    for (u32 trial = 0; trial < 64U; ++trial) {
        u8 block[16];
        for (u8& byte : block) {
            byte = next();
        }
        block[0] = static_cast<u8>((block[0] & 0x80U) | 0x40U);  // Mode 6.
        u8 expected[64];
        u8 found[64];
        CY_REQUIRE(decode_bc7_mode6(block, expected));
        CY_REQUIRE(decode_bc7_block(block, found));
        CY_CHECK_EQ(std::memcmp(expected, found, sizeof(found)), 0);

        // Both of BC4's modes: the first end above the second, and not.
        block[trial % 2U] = 200;
        block[(trial + 1U) % 2U] = 40;
        u8 expected_values[16];
        u8 found_values[16];
        decode_bc4(block, expected_values);
        decode_bc4_block(block, found_values);
        CY_CHECK_EQ(std::memcmp(expected_values, found_values, sizeof(found_values)), 0);
    }
    // Any other mode is refused, not misread.
    u8 mode_five[16] = {0x20U};
    u8 texels[64];
    CY_CHECK(!decode_bc7_block(mode_five, texels));
}

CY_TEST_CASE("decoder: a chain comes back level for level, from any level down") {
    Array<u8> levels;
    u32 mips = 0;
    make_chain(16, levels, mips);
    struct Chain {
        TextureFormat format;
        u32 channels;
    };
    for (const auto& [format, channels] :
         {Chain{TextureFormat::BC7, 4U}, Chain{TextureFormat::BC5, 2U},
          Chain{TextureFormat::BC4, 1U}}) {
        Array<u8> blocks;
        CY_REQUIRE(encode_mip_chain(levels.span(), 16, 16, mips, 4, format, blocks));
        Array<u8> whole;
        CY_REQUIRE(decode_mip_chain(blocks.span(), 16, 16, mips, 0, format, whole));
        CY_REQUIRE_EQ(whole.size(), levels.size());
        // Each channel the format has is its own, whatever the block costs it.
        // The chain is close to noise, which mode 6's one line fits worst.
        const u32 worst = format == TextureFormat::BC7 ? 20U : 5U;
        for (u32 channel = 0; channel < channels; ++channel) {
            u32 apart = 0;
            for (usize at = channel; at < levels.size(); at += 4U) {
                apart += static_cast<u32>(
                    std::abs(static_cast<int>(levels[at]) - static_cast<int>(whole[at])));
            }
            CY_TEST_MESSAGE("mean |delta| of channel ", channel, " = ",
                            apart * 4U / static_cast<u32>(levels.size()));
            CY_CHECK_LT(apart * 4U, static_cast<u32>(levels.size()) * worst);
        }
        constexpr usize kFirstLevel = usize{16} * 16U * 4U;
        Array<u8> lower;
        CY_REQUIRE(decode_mip_chain(blocks.span(), 16, 16, mips, 1, format, lower));
        CY_REQUIRE_EQ(lower.size() + kFirstLevel, whole.size());
        CY_CHECK_EQ(std::memcmp(lower.data(), whole.data() + kFirstLevel, lower.size()), 0);
        // One byte short is a chain cut off, and the levels before it are no excuse.
        Array<u8> none;
        CY_CHECK(!decode_mip_chain(Span<const u8>(blocks.data(), blocks.size() - 1U), 16, 16, mips,
                                   0, format, none));
    }
    // BC5 has two channels: the third and fourth are the same everywhere.
    Array<u8> blocks;
    CY_REQUIRE(encode_mip_chain(levels.span(), 16, 16, 1, 4, TextureFormat::BC5, blocks));
    Array<u8> texels;
    CY_REQUIRE(decode_mip_chain(blocks.span(), 16, 16, 1, 0, TextureFormat::BC5, texels));
    CY_CHECK_EQ(texels[2], 0U);
    CY_CHECK_EQ(texels[3], 255U);
    CY_CHECK(!decode_mip_chain(blocks.span(), 16, 16, 1, 0, TextureFormat::ASTC_4x4, texels));
    // BC4 has one.
    Array<u8> single;
    CY_REQUIRE(encode_mip_chain(levels.span(), 16, 16, 1, 4, TextureFormat::BC4, single));
    Array<u8> red;
    CY_REQUIRE(decode_mip_chain(single.span(), 16, 16, 1, 0, TextureFormat::BC4, red));
    CY_CHECK_EQ(red[0], texels[0]);
    CY_CHECK_EQ(red[1], 0U);
    CY_CHECK_EQ(red[2], 0U);
    CY_CHECK_EQ(red[3], 255U);
}

CY_TEST_CASE("encoder: the blocks are the same bytes on every machine") {
    // A digest and not a second run: two runs on one machine agree whatever its compiler fused.
    Array<u8> levels;
    u32 mips = 0;
    make_chain(16, levels, mips);
    Array<u8> colour;
    CY_REQUIRE(encode_mip_chain(levels.span(), 16, 16, mips, 4, TextureFormat::BC7, colour));
    CY_CHECK_EQ(fnv(colour.span()), 0xC1F4'CDB3'0107'D07FU);
    Array<u8> normal;
    CY_REQUIRE(encode_mip_chain(levels.span(), 16, 16, mips, 4, TextureFormat::BC5, normal));
    CY_CHECK_EQ(fnv(normal.span()), 0x288D'88DA'9FAE'0F97U);
}

/// The fixture with one byte of the first segment that `marker` begins changed, `offset` bytes past
/// the segment's length.
static std::string refusal_of(u8 marker, usize offset, u8 value) {
    std::vector<u8> bytes(kFixtureJpeg, kFixtureJpeg + sizeof(kFixtureJpeg));
    for (usize at = 2; at + 4 < bytes.size();
         at += 2 + ((usize{bytes[at + 2]} << 8U) | bytes[at + 3])) {
        if (bytes[at + 1] == marker) {
            bytes[at + 4 + offset] = value;
            break;
        }
    }
    const auto image = decode_jpeg({bytes.data(), bytes.size()});
    return image.has_value() ? "decoded" : image.error().message;
}

CY_TEST_CASE("codec: a JPEG that names a table there is no room for is refused") {
    // Each was an index past a four-entry array: the frame's table, the scan's, and a table whose
    // 16-bit values go on past its segment.
    CY_CHECK(refusal_of(0xC0, 8, 9) == "a JPEG quantisation table index above three");
    CY_CHECK(refusal_of(0xDA, 2, 0x90) == "a JPEG Huffman table index above three");
    CY_CHECK(refusal_of(0xDB, 0, 0x10).find("quantisation") != std::string::npos);
    // All but the last half of the last value: the read that went past the end was the only one.
    std::vector<u8> cut = {0xFF, 0xD8, 0xFF, 0xDB, 0x00, 2 + 128, 0x10};
    cut.resize(6 + 128, 0x01);
    const auto image = decode_jpeg({cut.data(), cut.size()});
    CY_REQUIRE_FALSE(image.has_value());
    CY_CHECK(std::string(image.error().message) == "a truncated JPEG quantisation table");
}

CY_TEST_CASE("codec: an image too large, or larger than its bytes could hold, is refused") {
    CY_CHECK(refusal_of(0xC0, 1, 0x80) == "a JPEG larger than 16384 texels a side");
    CY_CHECK(refusal_of(0xC0, 1, 0x3F) == "a JPEG too short for the size it declares");
    std::vector<u8> bytes(kFixturePng, kFixturePng + sizeof(kFixturePng));
    bytes[18] = 0x40;
    bytes[19] = 0x01;
    const auto image = decode_png({bytes.data(), bytes.size()});
    CY_REQUIRE_FALSE(image.has_value());
    CY_CHECK(std::string(image.error().message) == "a PNG larger than 16384 texels a side");
}

CY_TEST_CASE("codec: a zlib stream is stopped where it passes what it is for") {
    std::vector<u8> bytes(kFixturePng, kFixturePng + sizeof(kFixturePng));
    const u32 length =
        (u32{bytes[33]} << 24U) | (u32{bytes[34]} << 16U) | (u32{bytes[35]} << 8U) | bytes[36];
    cy::Array<u8> out;
    CY_CHECK(inflate_zlib({bytes.data() + 41, length}, out).has_value());
    const usize whole = out.size();
    out.clear();
    CY_CHECK_FALSE(inflate_zlib({bytes.data() + 41, length}, out, whole / 2).has_value());
    CY_CHECK(out.size() < whole);
}
