# Tasks — adopt Mbed TLS, and the requirements that waited on it

## 1. Dependencies

- [x] 1.1 Pin Mbed TLS 3.6.8, lz4 1.10.0 and libdeflate 1.25 in `deps/manifest.toml`, with licence files and justifications
- [x] 1.2 `deps/mbedtls/cy_mbedtls_config.h`: AES, GCM, SHA-256, HMAC, HKDF, entropy, CTR_DRBG and nothing else
- [x] 1.3 `cmake/dependencies.cmake`: configure hooks for the three; Slang uses the pinned lz4
- [x] 1.4 Regenerate THIRD_PARTY.md

## 2. `cy::core-crypto`

- [x] 2.1 `crypto.h`: SHA-256, HMAC-SHA-256, HKDF-SHA-256, AES-256-GCM seal and open, CSPRNG, wipe
- [x] 2.2 `unit.crypto`: FIPS 180-4, RFC 4231, RFC 5869 and McGrew–Viega vectors; refusal cases

## 3. Compression

- [x] 3.1 LZ4 (HC at the dense level) and raw DEFLATE in `compression.cpp`; every method available
- [x] 3.2 `integration.assets_codec`: round trips at every level, framing, truncation, and streams another encoder wrote

## 4. Package encryption

- [x] 4.1 The encryption record, the per-package key and the offset nonces (`package_format.h`)
- [x] 4.2 `PackageWriter::set_encryption`: seal frames after compression, the directory, the header tag
- [x] 4.3 `PackageReader`: authenticate the header before trusting offsets; open frames on read; never map a sealed entry; `decode_stored` for the staged load
- [x] 4.4 `integration.assets_io` and `integration.assets_loading` cases

## 5. Sealed save scopes

- [x] 5.1 `confidentiality.h`: the envelope, the synthetic nonce, seal and open
- [x] 5.2 `SaveArchive`: seal covered scopes and journal entries; hash before opening; `LoadFailure::KeyRejected`
- [x] 5.3 `integration.save_archive` cases: round trip, no plaintext, tamper named by hash, another key, dedup, journal, compression first

## 6. Records

- [x] 6.1 Map the three requirements in `tools/roadmap/requirements-coverage.toml`; regenerate the 1.0 record and status lists
- [x] 6.2 Module READMEs; `evidence/falsification.txt`
