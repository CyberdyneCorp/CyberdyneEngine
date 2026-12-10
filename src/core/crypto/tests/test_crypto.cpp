// SPDX-License-Identifier: MIT
// `core/crypto` against published known-answer vectors, and the refusals an AEAD owes its callers.
//
// Every vector is quoted from its standard, not produced by this library: FIPS 180-4's examples for
// SHA-256, RFC 4231 for HMAC-SHA-256, RFC 5869 for HKDF-SHA-256, and McGrew and Viega's GCM
// specification (test cases 14 and 16, the AES-256 ones) for AES-GCM.

#include <cy/core/crypto/crypto.h>
#include <cy/test/test.h>

#include <cstring>
#include <string_view>

using namespace cy::crypto;
using cy::u8;
using cy::usize;

namespace {

/// Decode lowercase hex into `out`, which must be exactly half its length.
void from_hex(std::string_view text, cy::Span<u8> out) {
    CY_REQUIRE_EQ(text.size(), out.size() * 2);
    const auto nibble = [](char c) -> u8 {
        return static_cast<u8>(c <= '9' ? c - '0' : c - 'a' + 10);
    };
    for (usize i = 0; i < out.size(); ++i) {
        out[i] = static_cast<u8>((nibble(text[2 * i]) << 4) | nibble(text[(2 * i) + 1]));
    }
}

template <usize N>
bool equals_hex(const u8 (&bytes)[N], std::string_view text) {
    u8 expected[N] = {};
    from_hex(text, cy::Span<u8>(expected));
    return std::memcmp(bytes, expected, N) == 0;
}

cy::Span<const u8> text_bytes(std::string_view text) {
    return {reinterpret_cast<const u8*>(text.data()), text.size()};
}

/// McGrew and Viega, test case 16: AES-256, a 60-byte plaintext and 20 bytes of associated data.
struct Case16 {
    SymmetricKey key;
    AeadNonce nonce;
    u8 plaintext[60] = {};
    u8 associated[20] = {};

    Case16() {
        from_hex("feffe9928665731c6d6a8f9467308308feffe9928665731c6d6a8f9467308308",
                 cy::Span<u8>(key.bytes));
        from_hex("cafebabefacedbaddecaf888", cy::Span<u8>(nonce.bytes));
        from_hex(
            "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a72"
            "1c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39",
            cy::Span<u8>(plaintext));
        from_hex("feedfacedeadbeeffeedfacedeadbeefabaddad2", cy::Span<u8>(associated));
    }
};

constexpr std::string_view kCase16Ciphertext =
    "522dc1f099567d07f47f37a32a84427d643a8cdcbfe5c0c97598a2bd2555d1aa"
    "8cb08e48590dbb3da7b08b1056828838c5f61e6393ba7a0abcc9f662";
constexpr std::string_view kCase16Tag = "76fc6ece0f4e1768cddf8853bb2d551b";

}  // namespace

CY_TEST_CASE("SHA-256 answers the FIPS 180-4 examples") {
    CY_CHECK(equals_hex(sha256(text_bytes("abc")).bytes,
                        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    CY_CHECK(equals_hex(sha256(text_bytes("")).bytes,
                        "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
    CY_CHECK(equals_hex(
        sha256(text_bytes("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")).bytes,
        "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
}

CY_TEST_CASE("HMAC-SHA-256 answers RFC 4231") {
    u8 key1[20];
    std::memset(key1, 0x0b, sizeof(key1));
    CY_CHECK(equals_hex(hmac_sha256(cy::Span<const u8>(key1), text_bytes("Hi There")).bytes,
                        "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7"));
    CY_CHECK(equals_hex(
        hmac_sha256(text_bytes("Jefe"), text_bytes("what do ya want for nothing?")).bytes,
        "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"));
    // Test case 6: a key longer than SHA-256's block is hashed first.
    u8 key6[131];
    std::memset(key6, 0xaa, sizeof(key6));
    CY_CHECK(
        equals_hex(hmac_sha256(cy::Span<const u8>(key6),
                               text_bytes("Test Using Larger Than Block-Size Key - Hash Key First"))
                       .bytes,
                   "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54"));
}

CY_TEST_CASE("HKDF-SHA-256 answers RFC 5869") {
    u8 input_key[22];
    std::memset(input_key, 0x0b, sizeof(input_key));
    u8 salt[13];
    for (usize i = 0; i < sizeof(salt); ++i) {
        salt[i] = static_cast<u8>(i);
    }
    u8 info[10];
    for (usize i = 0; i < sizeof(info); ++i) {
        info[i] = static_cast<u8>(0xf0 + i);
    }
    u8 out[42] = {};
    CY_REQUIRE(hkdf_sha256(cy::Span<const u8>(input_key), cy::Span<const u8>(salt),
                           cy::Span<const u8>(info), cy::Span<u8>(out))
                   .has_value());
    CY_CHECK(equals_hex(out,
                        "3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf"
                        "34007208d5b887185865"));

    u8 too_long[(255 * 32) + 1] = {};
    CY_CHECK_FALSE(
        hkdf_sha256(cy::Span<const u8>(input_key), {}, {}, cy::Span<u8>(too_long)).has_value());
}

CY_TEST_CASE("AES-256-GCM answers McGrew and Viega test case 14") {
    const SymmetricKey key;  // all zero
    const AeadNonce nonce;   // all zero
    const u8 plaintext[16] = {};
    u8 ciphertext[16] = {};
    AeadTag tag;
    CY_REQUIRE(
        aead_seal(key, nonce, {}, cy::Span<const u8>(plaintext), cy::Span<u8>(ciphertext), tag)
            .has_value());
    CY_CHECK(equals_hex(ciphertext, "cea7403d4d606b6e074ec5d3baf39d18"));
    CY_CHECK(equals_hex(tag.bytes, "d0d1c8a799996bf0265b98b5d48ab919"));
}

CY_TEST_CASE("AES-256-GCM answers McGrew and Viega test case 16, both ways") {
    const Case16 vector;
    u8 ciphertext[60] = {};
    AeadTag tag;
    CY_REQUIRE(aead_seal(vector.key, vector.nonce, cy::Span<const u8>(vector.associated),
                         cy::Span<const u8>(vector.plaintext), cy::Span<u8>(ciphertext), tag)
                   .has_value());
    CY_CHECK(equals_hex(ciphertext, kCase16Ciphertext));
    CY_CHECK(equals_hex(tag.bytes, kCase16Tag));

    u8 opened[60] = {};
    CY_REQUIRE(aead_open(vector.key, vector.nonce, cy::Span<const u8>(vector.associated),
                         cy::Span<const u8>(ciphertext), tag, cy::Span<u8>(opened))
                   .has_value());
    CY_CHECK(std::memcmp(opened, vector.plaintext, sizeof(opened)) == 0);
}

CY_TEST_CASE("AES-256-GCM refuses a wrong key, an altered byte, nonce or associated data") {
    const Case16 vector;
    u8 ciphertext[60] = {};
    AeadTag tag;
    CY_REQUIRE(aead_seal(vector.key, vector.nonce, cy::Span<const u8>(vector.associated),
                         cy::Span<const u8>(vector.plaintext), cy::Span<u8>(ciphertext), tag)
                   .has_value());

    const auto refused = [&](const SymmetricKey& key, const AeadNonce& nonce,
                             cy::Span<const u8> associated, cy::Span<const u8> sealed) {
        u8 opened[60];
        std::memset(opened, 0x5a, sizeof(opened));
        const cy::Status status =
            aead_open(key, nonce, associated, sealed, tag, cy::Span<u8>(opened));
        // Nothing a caller could mistake for plaintext is left behind.
        u8 zero[60] = {};
        CY_CHECK(std::memcmp(opened, zero, sizeof(opened)) == 0);
        return !status.has_value() && status.error().code == cy::ErrorCode::PermissionDenied;
    };

    SymmetricKey wrong_key = vector.key;
    wrong_key.bytes[31] ^= 0x01;
    CY_CHECK(refused(wrong_key, vector.nonce, cy::Span<const u8>(vector.associated),
                     cy::Span<const u8>(ciphertext)));

    u8 altered[60];
    std::memcpy(altered, ciphertext, sizeof(altered));
    altered[17] ^= 0x80;
    CY_CHECK(refused(vector.key, vector.nonce, cy::Span<const u8>(vector.associated),
                     cy::Span<const u8>(altered)));

    AeadNonce other_nonce = vector.nonce;
    other_nonce.bytes[0] ^= 0x01;
    CY_CHECK(refused(vector.key, other_nonce, cy::Span<const u8>(vector.associated),
                     cy::Span<const u8>(ciphertext)));

    u8 other_associated[20];
    std::memcpy(other_associated, vector.associated, sizeof(other_associated));
    other_associated[19] ^= 0x01;
    CY_CHECK(refused(vector.key, vector.nonce, cy::Span<const u8>(other_associated),
                     cy::Span<const u8>(ciphertext)));
}

CY_TEST_CASE("The CSPRNG fills a buffer and never repeats a key") {
    const auto first = random_key();
    const auto second = random_key();
    CY_REQUIRE(first.has_value());
    CY_REQUIRE(second.has_value());
    CY_CHECK(std::memcmp(first.value().bytes, second.value().bytes, SymmetricKey::kByteLength) !=
             0);

    // Larger than one generator request, so the chunking is exercised; and not all one value.
    u8 bytes[3000] = {};
    CY_REQUIRE(random_bytes(cy::Span<u8>(bytes)).has_value());
    usize zeros = 0;
    for (const u8 byte : bytes) {
        zeros += byte == 0 ? 1 : 0;
    }
    CY_CHECK(zeros < 100);  // about 12 expected; a buffer the generator never wrote has 3000
}

CY_TEST_CASE("Digests compare by value") {
    const Digest256 a = sha256(text_bytes("abc"));
    Digest256 b = a;
    CY_CHECK(a == b);
    b.bytes[31] ^= 0x01;
    CY_CHECK(a != b);
}

CY_TEST_CASE("A derived key depends on the salt and on the purpose") {
    const Case16 vector;
    const auto one = derive_key(vector.key, text_bytes("salt-one"), text_bytes("purpose"));
    const auto two = derive_key(vector.key, text_bytes("salt-two"), text_bytes("purpose"));
    const auto other = derive_key(vector.key, text_bytes("salt-one"), text_bytes("other"));
    CY_REQUIRE(one.has_value());
    CY_REQUIRE(two.has_value());
    CY_REQUIRE(other.has_value());
    CY_CHECK(std::memcmp(one.value().bytes, two.value().bytes, SymmetricKey::kByteLength) != 0);
    CY_CHECK(std::memcmp(one.value().bytes, other.value().bytes, SymmetricKey::kByteLength) != 0);
}
