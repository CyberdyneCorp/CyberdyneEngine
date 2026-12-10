# Proposal

## Why

The 1.0 triage (`m11e-triage`, decision "Adopt mbedTLS") moved three requirement rows from deferral
to work. All three waited on one dependency decision:

- `core-assets-and-io` — **Compression and cryptography**: `core/compression` SHALL provide LZ4,
  Zstd and Deflate, and `core/crypto` SHALL provide SHA-256, BLAKE3, HMAC, AES-GCM and a CSPRNG from
  a vetted implementation. Only Zstd and BLAKE3 existed.
- `core-assets-and-io` — **Package format**: the encrypted-directory and encrypted-payload flags were
  declared and refused on open, so encryption "applied after compression" was a declaration.
- `save-and-persistence` — **Integrity and confidentiality**: integrity was complete; confidentiality
  was absent, and `src/save/README.md` recorded closing it as "a dependency decision (mbedTLS) rather
  than a coding task".

`thirdparty-dependencies` already names mbedTLS (Cryptography) and LZ4 (Compression) in the intended
dependency set. Deflate has no library there.

## What Changes

- Pin **Mbed TLS 3.6.8** (LTS, Apache-2.0), **lz4 1.10.0** (BSD-2-Clause) and **libdeflate 1.25**
  (MIT) in `deps/manifest.toml`, built from source by FetchContent on every target. THIRD_PARTY.md is
  regenerated. Mbed TLS is built with the engine's own configuration,
  `deps/mbedtls/cy_mbedtls_config.h`, which compiles AES, GCM, SHA-256, HMAC, HKDF, the entropy
  collector and CTR_DRBG and nothing else.
- Slang bundles its own copy of lz4 under the same target name. Slang is pointed at the pinned one
  (`SLANG_USE_SYSTEM_LZ4`), so the build has exactly one lz4.
- Add `cy::core-crypto` (`src/core/crypto/`, layer core): SHA-256, HMAC-SHA-256, HKDF-SHA-256,
  AES-256-GCM seal and open, and a CSPRNG, behind `<cy/core/crypto/crypto.h>`. No Mbed TLS type
  appears in an engine header.
- Implement `CompressionMethod::Lz4` (LZ4, HC for the dense level) and `::Deflate` (raw DEFLATE,
  RFC 1951) in `compression.cpp`. Every method is now available.
- Implement package encryption. `PackageWriter::set_encryption` seals the directory, the payload, or
  both. `PackageOpenOptions::key` opens them. The format version does not change: an encrypted
  package was already refused by every reader.
- Add sealed save scopes. `ArchiveConfig::confidentiality` names the scopes whose chunks and journal
  entries are sealed (`cy/save/confidentiality.h`). Chunks are still named and verified by their
  content hash. `LoadFailure::KeyRejected` is new.
- Map the three requirements in `tools/roadmap/requirements-coverage.toml` to the cases that prove
  them.

## Capabilities

### Modified Capabilities

- `thirdparty-dependencies`: Deflate joins the Compression row as libdeflate.
- `core-assets-and-io`: package encryption's construction and refusals are specified.
- `save-and-persistence`: sealed scopes, verified by hash before they are opened, and the key
  refusal as a structured failure.

## Impact

- New module `cy::core-crypto`. `cy::core-assets` and `cy::save` link it.
- Three new runtime dependencies on every platform, iOS included.
- `LoadFailure` gains an enumerator. No ABI entry changes: neither enum crosses the C ABI.
