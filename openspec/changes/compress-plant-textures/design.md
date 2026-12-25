# Design

## Three images and not two

A leaf had a colour image and a detail image: the normal's slope in red and green, openness in blue. The importer's
BC7 writes mode 6, one line through all the channels of a block, and slope and openness do not share one. Measured on
the first level, against the pictures, as the root mean square of 255:

| | BC7, all three | BC5 and BC4 |
|---|---|---|
| fir, slope | 11.8 | 3.3 |
| broadleaf, slope | 8.6 | 2.6 |
| shrub, slope | 12.0 | 3.3 |
| fern, slope | 3.3 | 1.4 |

The largest single error goes from 215 to 18. BC5 has no third channel, so openness is a BC4 image, at half the size
of the other two. Decoding a leaf's normal in the shader is unchanged: it never read a z.

The openness image is the standard material's `detail_texture`. The plants' shader is the only one that reads it.

## Coverage

A mip's alpha is scaled before it is encoded, so that the cut-out keeps the share of texels the first level has. BC7
moves an alpha across the cut in fewer than two texels in ten thousand, and every level down to 16 texels a side stays
within 0.013 of what it was. The test measures the decoded blocks and not what they were encoded from.

## A device without the formats

The images are decoded once, on load, at full size: RGBA8 for colour, two channels for the normal, one for openness,
38.8 MB in all. The ground is decoded at half size, but a leaf at half size is a different leaf. The capability is
asked of the device, per format. Metal reports these formats on a Mac and not on iOS, but takes no SPIR-V, so it draws
no plants today and loads none.

## Cook

Reading the pictures, filtering and encoding every plant takes 1.8 s on one core in a Development build. The encoder is
a pure function of its input that the importer's tests hold to a digest. The coverage filter was not: it took the sRGB
curve from the C library's `pow`, whose last bits differ between platforms. It now finds the curve by Newton's method,
as the RTS map's cook does, and is built without fused multiply-adds, and its own test holds it to a digest. Four
bytes of the file changed.

GCC and Clang, each also at `-O3` for a processor with fused multiply-adds, cook the same file. No ARM or Windows
machine has cooked it yet; the digest tests are what will say so there.
