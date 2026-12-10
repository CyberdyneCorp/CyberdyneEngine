# `src/core/crypto` — SHA-256, HMAC, HKDF, AES-256-GCM and a CSPRNG

Layer 0, target `cy::core-crypto`, header `<cy/core/crypto/crypto.h>`, namespace `cy::crypto`.
Governed by `core-assets-and-io` — "Compression and cryptography": `core/crypto` SHALL provide
SHA-256, BLAKE3, HMAC, AES-GCM and a CSPRNG, backed by a vetted third-party implementation rather
than hand-rolled primitives. BLAKE3 is the content hash in `src/core/assets/` (`hash.h`); this
module is the rest.

**No primitive is written here.** Every function wraps Mbed TLS 3.6 (LTS), pinned in
`deps/manifest.toml` and built with the engine's own configuration, `deps/mbedtls/cy_mbedtls_config.h`,
which replaces the library's default one and compiles exactly AES, GCM, SHA-256, the message-digest
layer for HMAC, HKDF, the entropy collector and CTR_DRBG — no TLS, X.509, public-key or PSA code.
`src/crypto.cpp` is the only translation unit in the engine that includes an Mbed TLS header.

| Function | Standard | Known-answer vectors in `unit.crypto` |
|---|---|---|
| `sha256` | FIPS 180-4 | "abc", the empty message, the 448-bit message |
| `hmac_sha256` | RFC 2104 | RFC 4231 test cases 1, 2 and 6 (a key longer than a block) |
| `hkdf_sha256`, `derive_key` | RFC 5869 | test case 1 |
| `aead_seal`, `aead_open` | AES-256-GCM, NIST SP 800-38D | McGrew and Viega test cases 14 and 16, both ways |
| `random_bytes`, `random_key` | CTR_DRBG, NIST SP 800-90A, seeded from the operating system | — |

**The AEAD does not choose nonces.** A repeated nonce under one key loses both confidentiality and
authenticity in GCM, so each caller owns uniqueness and documents it: the package format derives a
key per package from a fresh salt and numbers its nonces by file offset (`package.h`); the save
archive derives its nonces from the chunk's own bytes with HMAC (`src/save/include/cy/save/confidentiality.h`).

**`aead_open` is an authentication result, not a diagnosis.** A wrong key, a wrong nonce and altered
bytes are indistinguishable by design, and it reports all of them as `PermissionDenied` with the
output zeroed. A caller that must say which — the save archive, whose specification forbids
describing encryption as integrity — checks a content hash first.

**Who uses it.** `cy::core-assets` (package encryption) and `cy::save` (sealed save scopes).
Monocypher remains the secure transport's and the shipping signature's library
(`src/networking/`, `tools/ship/`): AES-GCM is not in it, and nothing here replaces what it does.
