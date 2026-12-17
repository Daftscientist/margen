// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// PAL's CryptoDigest without a crypto library. WebKit's ports implement it over libgcrypt (GTK, WPE), OpenSSL or
// CommonCrypto; none of them is part of Margen's build. The engine uses digests for Subresource Integrity and for the
// hashes of Content Security Policy sources, which need SHA-256, SHA-384 and SHA-512, so this file computes the
// SHA-2 family itself, as FIPS 180-4 ("Secure Hash Standard") specifies it, and SHA-1 through WTF's own SHA1.
// Nothing here is secret-dependent beyond the message bytes, and the engine hashes public content only, so the code
// makes no attempt at constant-time behaviour.

#include "config.h"
#include <pal/crypto/CryptoDigest.h>

#include <array>
#include <bit>
#include <wtf/SHA1.h>
#include <wtf/StdLibExtras.h>
#include <wtf/TZoneMallocInlines.h>

namespace PAL::Crypto {

WTF_MAKE_TZONE_ALLOCATED_IMPL(CryptoDigest);

struct CryptoDigestContext {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(CryptoDigestContext);
    virtual ~CryptoDigestContext() = default;
    virtual void addBytes(std::span<const uint8_t>) = 0;
    // The digest of the bytes added so far. Adding more bytes afterwards continues the same message.
    virtual Vector<uint8_t> computeHash() const = 0;
};

namespace {

class SHA1Context final : public CryptoDigestContext {
public:
    void addBytes(std::span<const uint8_t> bytes) final { m_sha1.addBytes(bytes); }
    Vector<uint8_t> computeHash() const final
    {
        // WTF::SHA1::computeHash finishes the message and resets the object; finish a copy instead.
        auto copy = m_sha1;
        SHA1::Digest digest;
        copy.computeHash(digest);
        return Vector<uint8_t>(std::span<const uint8_t> { digest });
    }

private:
    SHA1 m_sha1;
};

// Section 4.2.2: the first 32 bits of the fractional parts of the cube roots of the first 64 primes.
constexpr std::array<uint32_t, 64> sha256RoundConstants {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

// Section 4.2.3: the first 64 bits of the fractional parts of the cube roots of the first 80 primes.
constexpr std::array<uint64_t, 80> sha512RoundConstants {
    0x428a2f98d728ae22, 0x7137449123ef65cd, 0xb5c0fbcfec4d3b2f, 0xe9b5dba58189dbbc, 0x3956c25bf348b538,
    0x59f111f1b605d019, 0x923f82a4af194f9b, 0xab1c5ed5da6d8118, 0xd807aa98a3030242, 0x12835b0145706fbe,
    0x243185be4ee4b28c, 0x550c7dc3d5ffb4e2, 0x72be5d74f27b896f, 0x80deb1fe3b1696b1, 0x9bdc06a725c71235,
    0xc19bf174cf692694, 0xe49b69c19ef14ad2, 0xefbe4786384f25e3, 0x0fc19dc68b8cd5b5, 0x240ca1cc77ac9c65,
    0x2de92c6f592b0275, 0x4a7484aa6ea6e483, 0x5cb0a9dcbd41fbd4, 0x76f988da831153b5, 0x983e5152ee66dfab,
    0xa831c66d2db43210, 0xb00327c898fb213f, 0xbf597fc7beef0ee4, 0xc6e00bf33da88fc2, 0xd5a79147930aa725,
    0x06ca6351e003826f, 0x142929670a0e6e70, 0x27b70a8546d22ffc, 0x2e1b21385c26c926, 0x4d2c6dfc5ac42aed,
    0x53380d139d95b3df, 0x650a73548baf63de, 0x766a0abb3c77b2a8, 0x81c2c92e47edaee6, 0x92722c851482353b,
    0xa2bfe8a14cf10364, 0xa81a664bbc423001, 0xc24b8b70d0f89791, 0xc76c51a30654be30, 0xd192e819d6ef5218,
    0xd69906245565a910, 0xf40e35855771202a, 0x106aa07032bbd1b8, 0x19a4c116b8d2d0c8, 0x1e376c085141ab53,
    0x2748774cdf8eeb99, 0x34b0bcb5e19b48a8, 0x391c0cb3c5c95a63, 0x4ed8aa4ae3418acb, 0x5b9cca4f7763e373,
    0x682e6ff3d6b2b8a3, 0x748f82ee5defb2fc, 0x78a5636f43172f60, 0x84c87814a1f0ab72, 0x8cc702081a6439ec,
    0x90befffa23631e28, 0xa4506cebde82bde9, 0xbef9a3f7b2c67915, 0xc67178f2e372532b, 0xca273eceea26619c,
    0xd186b8c721c0c207, 0xeada7dd6cde0eb1e, 0xf57d4f7fee6ed178, 0x06f067aa72176fba, 0x0a637dc5a2c898a6,
    0x113f9804bef90dae, 0x1b710b35131c471b, 0x28db77f523047d84, 0x32caab7b40c72493, 0x3c9ebe0a15c9bebc,
    0x431d67c49c100d4c, 0x4cc5d4becb3e42b6, 0x597f299cfc657e2a, 0x5fcb6fab3ad6faec, 0x6c44198c4a475817,
};

// The functions of sections 4.1.2 (32-bit words) and 4.1.3 (64-bit words), and the number of rounds.
template<typename Word> struct SHA2Words;

template<> struct SHA2Words<uint32_t> {
    static constexpr const std::array<uint32_t, 64>& roundConstants = sha256RoundConstants;
    static constexpr uint32_t bigSigma0(uint32_t x) { return std::rotr(x, 2) ^ std::rotr(x, 13) ^ std::rotr(x, 22); }
    static constexpr uint32_t bigSigma1(uint32_t x) { return std::rotr(x, 6) ^ std::rotr(x, 11) ^ std::rotr(x, 25); }
    static constexpr uint32_t smallSigma0(uint32_t x) { return std::rotr(x, 7) ^ std::rotr(x, 18) ^ (x >> 3); }
    static constexpr uint32_t smallSigma1(uint32_t x) { return std::rotr(x, 17) ^ std::rotr(x, 19) ^ (x >> 10); }
};

template<> struct SHA2Words<uint64_t> {
    static constexpr const std::array<uint64_t, 80>& roundConstants = sha512RoundConstants;
    static constexpr uint64_t bigSigma0(uint64_t x) { return std::rotr(x, 28) ^ std::rotr(x, 34) ^ std::rotr(x, 39); }
    static constexpr uint64_t bigSigma1(uint64_t x) { return std::rotr(x, 14) ^ std::rotr(x, 18) ^ std::rotr(x, 41); }
    static constexpr uint64_t smallSigma0(uint64_t x) { return std::rotr(x, 1) ^ std::rotr(x, 8) ^ (x >> 7); }
    static constexpr uint64_t smallSigma1(uint64_t x) { return std::rotr(x, 19) ^ std::rotr(x, 61) ^ (x >> 6); }
};

// The two SHA-2 engines, FIPS 180-4 sections 6.2 (SHA-256: 32-bit words, 64-byte blocks, 64 rounds) and 6.4
// (SHA-512: 64-bit words, 128-byte blocks, 80 rounds). SHA-224 and SHA-384 are the same engines with other initial
// values (section 5.3), with the digest cut to 28 and 48 bytes.
template<typename Word, size_t digestLength>
class SHA2Context final : public CryptoDigestContext {
public:
    using Words = SHA2Words<Word>;
    static constexpr size_t blockSize = 16 * sizeof(Word);
    static constexpr size_t rounds = Words::roundConstants.size();
    using State = std::array<Word, 8>;
    using Block = std::array<uint8_t, blockSize>;

    explicit SHA2Context(const State& initialValue)
        : m_state(initialValue)
    {
    }

    void addBytes(std::span<const uint8_t> bytes) final
    {
        m_messageLength += bytes.size();
        while (!bytes.empty()) {
            size_t taken = std::min(bytes.size(), blockSize - m_bufferedLength);
            memcpySpan(std::span { m_buffer }.subspan(m_bufferedLength, taken), bytes.first(taken));
            m_bufferedLength += taken;
            bytes = bytes.subspan(taken);
            if (m_bufferedLength == blockSize) {
                processBlock(m_state, m_buffer);
                m_bufferedLength = 0;
            }
        }
    }

    Vector<uint8_t> computeHash() const final
    {
        // Padding (section 5.1): a 1 bit, zeros, then the message length in bits as a big-endian integer two words
        // long, so that the padded message is a whole number of blocks. Done on copies, so more bytes can follow.
        State state = m_state;
        Block block = m_buffer;
        size_t length = m_bufferedLength;
        block[length++] = 0x80;
        constexpr size_t lengthFieldSize = 2 * sizeof(Word);
        if (length > blockSize - lengthFieldSize) {
            std::fill(block.begin() + length, block.end(), 0);
            processBlock(state, block);
            length = 0;
        }
        std::fill(block.begin() + length, block.end(), 0);
        // The length in bits fits in 64 bits for any message a process can hold; the rest of the field stays zero.
        uint64_t bitLength = m_messageLength * 8;
        for (size_t i = 0; i < 8; ++i)
            block[blockSize - 1 - i] = static_cast<uint8_t>(bitLength >> (8 * i));
        processBlock(state, block);

        // The digest is the state's words, big-endian, cut to the digest length.
        Vector<uint8_t> digest;
        digest.reserveInitialCapacity(digestLength);
        for (size_t i = 0; i < digestLength; ++i)
            digest.append(static_cast<uint8_t>(state[i / sizeof(Word)] >> (8 * (sizeof(Word) - 1 - i % sizeof(Word)))));
        return digest;
    }

private:
    static void processBlock(State& state, const Block& block)
    {
        // Sections 6.2.2 and 6.4.2: prepare the message schedule, run the rounds, add the result to the state.
        std::array<Word, rounds> schedule;
        for (size_t t = 0; t < 16; ++t) {
            Word word = 0;
            for (size_t i = 0; i < sizeof(Word); ++i)
                word = (word << 8) | block[t * sizeof(Word) + i];
            schedule[t] = word;
        }
        for (size_t t = 16; t < rounds; ++t)
            schedule[t] = Words::smallSigma1(schedule[t - 2]) + schedule[t - 7] + Words::smallSigma0(schedule[t - 15]) + schedule[t - 16];

        auto [a, b, c, d, e, f, g, h] = state;
        for (size_t t = 0; t < rounds; ++t) {
            Word choose = (e & f) ^ (~e & g);
            Word majority = (a & b) ^ (a & c) ^ (b & c);
            Word t1 = h + Words::bigSigma1(e) + choose + Words::roundConstants[t] + schedule[t];
            Word t2 = Words::bigSigma0(a) + majority;
            h = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }
        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
        state[4] += e;
        state[5] += f;
        state[6] += g;
        state[7] += h;
    }

    State m_state;
    Block m_buffer { };
    size_t m_bufferedLength { 0 };
    uint64_t m_messageLength { 0 };
};

// Section 5.3: the initial hash values.
constexpr std::array<uint32_t, 8> sha224InitialValue { 0xc1059ed8, 0x367cd507, 0x3070dd17, 0xf70e5939, 0xffc00b31, 0x68581511, 0x64f98fa7, 0xbefa4fa4 };
constexpr std::array<uint32_t, 8> sha256InitialValue { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
constexpr std::array<uint64_t, 8> sha384InitialValue {
    0xcbbb9d5dc1059ed8, 0x629a292a367cd507, 0x9159015a3070dd17, 0x152fecd8f70e5939,
    0x67332667ffc00b31, 0x8eb44a8768581511, 0xdb0c2e0d64f98fa7, 0x47b5481dbefa4fa4,
};
constexpr std::array<uint64_t, 8> sha512InitialValue {
    0x6a09e667f3bcc908, 0xbb67ae8584caa73b, 0x3c6ef372fe94f82b, 0xa54ff53a5f1d36f1,
    0x510e527fade682d1, 0x9b05688c2b3e6c1f, 0x1f83d9abfb41bd6b, 0x5be0cd19137e2179,
};

} // namespace

CryptoDigest::CryptoDigest() = default;

CryptoDigest::~CryptoDigest() = default;

std::unique_ptr<CryptoDigest> CryptoDigest::create(CryptoDigest::Algorithm algorithm)
{
    auto digest = makeUnique<CryptoDigest>();
    switch (algorithm) {
    case Algorithm::SHA_1:
        digest->m_context = makeUnique<SHA1Context>();
        break;
    case Algorithm::DEPRECATED_SHA_224:
        digest->m_context = makeUnique<SHA2Context<uint32_t, 28>>(sha224InitialValue);
        break;
    case Algorithm::SHA_256:
        digest->m_context = makeUnique<SHA2Context<uint32_t, 32>>(sha256InitialValue);
        break;
    case Algorithm::SHA_384:
        digest->m_context = makeUnique<SHA2Context<uint64_t, 48>>(sha384InitialValue);
        break;
    case Algorithm::SHA_512:
        digest->m_context = makeUnique<SHA2Context<uint64_t, 64>>(sha512InitialValue);
        break;
    }
    RELEASE_ASSERT(digest->m_context);
    return digest;
}

void CryptoDigest::addBytes(std::span<const uint8_t> input)
{
    m_context->addBytes(input);
}

Vector<uint8_t> CryptoDigest::computeHash()
{
    return m_context->computeHash();
}

} // namespace PAL::Crypto
