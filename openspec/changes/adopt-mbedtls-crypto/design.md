# Design

## The dependency evaluation (`thirdparty-dependencies`, "Dependency policy")

| Criterion | Mbed TLS 3.6.8 | lz4 1.10.0 | libdeflate 1.25 |
|---|---|---|---|
| 1. Not differentiating | Cryptography never is, and the specification forbids hand-rolling it | A codec the specification names | A codec the specification names |
| 2. Mature, maintained | Trusted Firmware project. 3.6 is the long-term-support branch, with security releases committed to at least March 2027 | Reference implementation, in the Linux kernel, zstd's sibling | Widely packaged (Debian, Homebrew, vcpkg) and maintained by its author since 2016 |
| 3. Permissive licence | Apache-2.0 (dual-licensed GPL-2.0-or-later; Apache-2.0 is the one taken) | BSD-2-Clause (lib/) | MIT |
| 4. Isolated | `src/core/crypto/src/crypto.cpp` is the only includer. `crypto.h` carries no Mbed TLS type | `compression.cpp` only | `compression.cpp` only |
| 5. Bounded cost | Static `mbedcrypto` with a 11-option config: no TLS, X.509, public-key or PSA code. No transitive dependency | Two C files and HC. No transitive dependency | A handful of C files, built static with its zlib and gzip wrappers off. No transitive dependency |

**Why Mbed TLS and not Monocypher, which is already pinned.** Monocypher has no AES and no SHA-256.
The specification names AES-GCM, SHA-256 and HMAC, and `thirdparty-dependencies` names mbedTLS for
cryptography. Monocypher stays the transport's and the shipping signature's library.

**Why libdeflate and not zlib.** The engine needs whole-buffer DEFLATE only. Seekable framing makes
every frame a whole buffer, so zlib's streaming state machine is unused. libdeflate is faster both
ways and smaller. Its output is plain RFC 1951. A test decodes a stream that Python's zlib wrote, so
the format, not the library, is what is pinned.

**The configuration file replaces the default one.** `MBEDTLS_CONFIG_FILE` points at
`deps/mbedtls/cy_mbedtls_config.h`, so an upstream default turning something on cannot widen the
build. CTR_DRBG and the entropy collector are the CSPRNG. `MBEDTLS_HAVE_ASM`, AES-NI and the
Armv8 crypto extensions are enabled where the compiler targets them, and are runtime-detected.

**Slang's bundled lz4.** Slang adds `lz4_static` from its own `external/lz4` unless
`SLANG_USE_SYSTEM_LZ4` is on, and then it calls `find_package(lz4)`. The pinned lz4 is configured
first, and `cy__configure_slang` writes a stub `lz4-config.cmake` that resolves to the existing target.
That gives one lz4 in the link instead of a duplicate-target error.

## Package encryption

- **Record.** An encryption record follows the 112-byte header: a 32-byte salt from the CSPRNG,
  fresh for every write, then a 16-byte tag. The header's table offsets count it.
- **Key.** The package key is `HKDF-SHA-256(project key, salt, "cy.cypak.v1")`, so two packages
  never share a key.
- **Nonce.** Each nonce is a 4-byte domain (header, payload, directory) followed by the absolute
  8-byte file offset of what it seals. Under one package key, no two sealed regions share an offset
  within a domain, so no nonce repeats.
- **Header.** The tag is GMAC over the header and the salt. `open` checks it before trusting any
  table offset. A missing key, a wrong key and an altered header all give `PermissionDenied`.
- **Payload.** Each frame is sealed on its own, after compression, with its tag appended. A frame's
  stored offset is its compressed offset plus 16 bytes for each frame before it. A partial read
  opens only the frames it touches. An altered frame is an integrity failure (`Io`, counted in
  `integrity_failures`), and the rest of the package still reads.
- **Directory.** The directory is sealed with its tag after it, so asset ids are hidden.
- **Mapping.** An encrypted entry is never memory-mapped or aligned.
- **Reproducibility.** Encrypted packages are not byte-reproducible, because the salt is fresh.
  Plain packages still are.

## Sealed save chunks

- **Envelope.** `"CYSC"`, version 1, method (Zstd), reserved, uncompressed size, a 12-byte nonce, the
  ciphertext, and a 16-byte tag. The 24-byte header is the associated data.
- **Keys.** The sealing key and the naming key are separate HKDF derivations of the project key.
- **The nonce is synthetic: the first 12 bytes of HMAC-SHA-256(naming key, compressed bytes).** A
  random nonce would give an unchanged region new bytes and a new name on every commit, and the
  archive's incremental writes depend on content addressing. With a synthetic nonce:
  - the same plaintext under the same key always seals to the same bytes;
  - two different plaintexts share a nonce only on an HMAC collision;
  - what an observer learns is that two chunks are equal, which their equal names already said.
- **Integrity stays the content hash.** A sealed chunk is named and verified by the BLAKE3 hash of
  its stored bytes, and it is checked against that name even when `verify_on_load` is off. An
  altered chunk is therefore `CorruptChunk` naming its hash. Only a chunk whose hash matched and whose
  tag does not open is `KeyRejected`. That is "encryption SHALL NOT be described as integrity" made
  structural.
- **Journal entries are not content-named.** A tag failure on one says that either the key or the
  entry is at fault, and the detail says both.
