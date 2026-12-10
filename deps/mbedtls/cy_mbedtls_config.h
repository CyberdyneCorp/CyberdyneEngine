// SPDX-License-Identifier: MIT
// The Mbed TLS configuration this engine builds: the primitives `core-assets-and-io` and
// `save-and-persistence` name, and nothing else.
//
// cmake/dependencies.cmake hands this file to Mbed TLS as MBEDTLS_CONFIG_FILE, which REPLACES the
// library's default configuration rather than adjusting it. Everything not defined here is not
// compiled: no TLS, no X.509, no public-key cryptography, no PSA key store, no file system access.
// A primitive is added here when an engine interface needs it, and src/core/crypto/ is that
// interface — no other translation unit includes an Mbed TLS header.
//
// What each line is for:
//   AES, GCM, CIPHER   AES-256-GCM, the authenticated encryption packages and saves use.
//   AESNI, AESCE, ASM  the hardware AES paths on x86-64 and on Armv8 (Apple silicon, iOS). Each
//                      compiles to nothing on the other architecture, and both fall back to the
//                      constant-time software path on a processor without the extension.
//   SHA256, MD         SHA-256 and HMAC-SHA-256 through the message-digest layer.
//   HKDF               HKDF-SHA-256 (RFC 5869): one key per package and per purpose.
//   ENTROPY, CTR_DRBG  the CSPRNG: a CTR_DRBG (NIST SP 800-90A) seeded from the operating system's
//                      generator, which is what MBEDTLS_ENTROPY_C polls by default.
#ifndef CY_MBEDTLS_CONFIG_H
#define CY_MBEDTLS_CONFIG_H

#define MBEDTLS_HAVE_ASM
#define MBEDTLS_AESNI_C
#define MBEDTLS_AESCE_C

#define MBEDTLS_AES_C
#define MBEDTLS_CIPHER_C
#define MBEDTLS_GCM_C

#define MBEDTLS_SHA256_C
#define MBEDTLS_MD_C
#define MBEDTLS_HKDF_C

#define MBEDTLS_ENTROPY_C
#define MBEDTLS_CTR_DRBG_C

#endif  // CY_MBEDTLS_CONFIG_H
