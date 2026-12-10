#pragma once
// MeloWave Tune - Ed25519 (RFC 8032) verification, header-only, offline.
//
// Compact field arithmetic (radix 2^51, extended twisted-Edwards
// coordinates) + SHA-512. Plain portable C++17 (128-bit products are
// built from 32-bit halves) so MSVC compiles it too. The plugin only
// calls verify(); sign() and
// publicKeyFromSeed() exist so the standalone licence tests can build
// throwaway keypairs without any external dependency. No network, no
// JUCE, no dynamic allocation in the verify path beyond small vectors.
//
// Note: this is a correctness-focused implementation for licence
// verification (public inputs only); it is not constant-time and must
// not be used to protect secret-dependent operations in production
// signing (signing happens in tools/keygen.py via `cryptography`).
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace mwtune::ed25519 {

// ============================== SHA-512 ==============================
inline void sha512(const uint8_t* data, size_t len, uint8_t out[64])
{
    static const uint64_t K[80] = {
        0x428a2f98d728ae22ULL,0x7137449123ef65cdULL,0xb5c0fbcfec4d3b2fULL,0xe9b5dba58189dbbcULL,
        0x3956c25bf348b538ULL,0x59f111f1b605d019ULL,0x923f82a4af194f9bULL,0xab1c5ed5da6d8118ULL,
        0xd807aa98a3030242ULL,0x12835b0145706fbeULL,0x243185be4ee4b28cULL,0x550c7dc3d5ffb4e2ULL,
        0x72be5d74f27b896fULL,0x80deb1fe3b1696b1ULL,0x9bdc06a725c71235ULL,0xc19bf174cf692694ULL,
        0xe49b69c19ef14ad2ULL,0xefbe4786384f25e3ULL,0x0fc19dc68b8cd5b5ULL,0x240ca1cc77ac9c65ULL,
        0x2de92c6f592b0275ULL,0x4a7484aa6ea6e483ULL,0x5cb0a9dcbd41fbd4ULL,0x76f988da831153b5ULL,
        0x983e5152ee66dfabULL,0xa831c66d2db43210ULL,0xb00327c898fb213fULL,0xbf597fc7beef0ee4ULL,
        0xc6e00bf33da88fc2ULL,0xd5a79147930aa725ULL,0x06ca6351e003826fULL,0x142929670a0e6e70ULL,
        0x27b70a8546d22ffcULL,0x2e1b21385c26c926ULL,0x4d2c6dfc5ac42aedULL,0x53380d139d95b3dfULL,
        0x650a73548baf63deULL,0x766a0abb3c77b2a8ULL,0x81c2c92e47edaee6ULL,0x92722c851482353bULL,
        0xa2bfe8a14cf10364ULL,0xa81a664bbc423001ULL,0xc24b8b70d0f89791ULL,0xc76c51a30654be30ULL,
        0xd192e819d6ef5218ULL,0xd69906245565a910ULL,0xf40e35855771202aULL,0x106aa07032bbd1b8ULL,
        0x19a4c116b8d2d0c8ULL,0x1e376c085141ab53ULL,0x2748774cdf8eeb99ULL,0x34b0bcb5e19b48a8ULL,
        0x391c0cb3c5c95a63ULL,0x4ed8aa4ae3418acbULL,0x5b9cca4f7763e373ULL,0x682e6ff3d6b2b8a3ULL,
        0x748f82ee5defb2fcULL,0x78a5636f43172f60ULL,0x84c87814a1f0ab72ULL,0x8cc702081a6439ecULL,
        0x90befffa23631e28ULL,0xa4506cebde82bde9ULL,0xbef9a3f7b2c67915ULL,0xc67178f2e372532bULL,
        0xca273eceea26619cULL,0xd186b8c721c0c207ULL,0xeada7dd6cde0eb1eULL,0xf57d4f7fee6ed178ULL,
        0x06f067aa72176fbaULL,0x0a637dc5a2c898a6ULL,0x113f9804bef90daeULL,0x1b710b35131c471bULL,
        0x28db77f523047d84ULL,0x32caab7b40c72493ULL,0x3c9ebe0a15c9bebcULL,0x431d67c49c100d4cULL,
        0x4cc5d4becb3e42b6ULL,0x597f299cfc657e2aULL,0x5fcb6fab3ad6faecULL,0x6c44198c4a475817ULL};
    uint64_t h[8] = {0x6a09e667f3bcc908ULL,0xbb67ae8584caa73bULL,0x3c6ef372fe94f82bULL,0xa54ff53a5f1d36f1ULL,
                     0x510e527fade682d1ULL,0x9b05688c2b3e6c1fULL,0x1f83d9abfb41bd6bULL,0x5be0cd19137e2179ULL};
    auto rotr = [](uint64_t x, int n){ return (x >> n) | (x << (64 - n)); };

    std::vector<uint8_t> msg(data, data + len);
    const uint64_t bitLen = (uint64_t) len * 8;
    msg.push_back(0x80);
    while ((msg.size() % 128) != 112) msg.push_back(0);
    for (int i = 15; i >= 8; --i) msg.push_back(0);
    for (int i = 7; i >= 0; --i) msg.push_back((uint8_t)(bitLen >> (8 * i)));

    for (size_t off = 0; off < msg.size(); off += 128)
    {
        uint64_t w[80];
        for (int i = 0; i < 16; ++i)
        {
            w[i] = 0;
            for (int j = 0; j < 8; ++j) w[i] = (w[i] << 8) | msg[off + i * 8 + j];
        }
        for (int i = 16; i < 80; ++i)
        {
            uint64_t s0 = rotr(w[i-15],1) ^ rotr(w[i-15],8) ^ (w[i-15] >> 7);
            uint64_t s1 = rotr(w[i-2],19) ^ rotr(w[i-2],61) ^ (w[i-2] >> 6);
            w[i] = w[i-16] + s0 + w[i-7] + s1;
        }
        uint64_t a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],hh=h[7];
        for (int i = 0; i < 80; ++i)
        {
            uint64_t S1 = rotr(e,14) ^ rotr(e,18) ^ rotr(e,41);
            uint64_t ch = (e & f) ^ (~e & g);
            uint64_t t1 = hh + S1 + ch + K[i] + w[i];
            uint64_t S0 = rotr(a,28) ^ rotr(a,34) ^ rotr(a,39);
            uint64_t maj = (a & b) ^ (a & c) ^ (b & c);
            uint64_t t2 = S0 + maj;
            hh=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
        }
        h[0]+=a; h[1]+=b; h[2]+=c; h[3]+=d; h[4]+=e; h[5]+=f; h[6]+=g; h[7]+=hh;
    }
    for (int i = 0; i < 8; ++i)
        for (int j = 0; j < 8; ++j)
            out[i*8+j] = (uint8_t)(h[i] >> (56 - 8*j));
}

// ===================== field mod p = 2^255 - 19 =====================
struct Fe { uint64_t v[5]; };
inline constexpr uint64_t MASK51 = (1ULL << 51) - 1;

inline Fe feZero() { return Fe{{0,0,0,0,0}}; }
inline Fe feOne()  { return Fe{{1,0,0,0,0}}; }
inline Fe feD()    { return Fe{{0x34dca135978a3ULL,0x1a8283b156ebdULL,0x5e7a26001c029ULL,0x739c663a03cbbULL,0x52036cee2b6ffULL}}; }
inline Fe feD2()   { return Fe{{0x69b9426b2f159ULL,0x35050762add7aULL,0x3cf44c0038052ULL,0x6738cc7407977ULL,0x2406d9dc56dffULL}}; }
inline Fe feI()    { return Fe{{0x61b274a0ea0b0ULL,0xd5a5fc8f189dULL,0x7ef5e9cbd0c60ULL,0x78595a6804c9eULL,0x2b8324804fc1dULL}}; }

inline void feCarry(Fe& h)
{
    uint64_t c;
    c = h.v[0] >> 51; h.v[1] += c; h.v[0] &= MASK51;
    c = h.v[1] >> 51; h.v[2] += c; h.v[1] &= MASK51;
    c = h.v[2] >> 51; h.v[3] += c; h.v[2] &= MASK51;
    c = h.v[3] >> 51; h.v[4] += c; h.v[3] &= MASK51;
    c = h.v[4] >> 51; h.v[4] &= MASK51; h.v[0] += c * 19;
    c = h.v[0] >> 51; h.v[1] += c; h.v[0] &= MASK51;
}

inline Fe feAdd(const Fe& f, const Fe& g)
{
    Fe h; for (int i = 0; i < 5; ++i) h.v[i] = f.v[i] + g.v[i];
    feCarry(h); return h;
}
inline Fe feSub(const Fe& f, const Fe& g)
{
    // add 2p limbwise to stay positive: 2p = [2^52-38, 2^52-2 x4]
    Fe h;
    h.v[0] = f.v[0] + ((1ULL<<52) - 38) - g.v[0];
    for (int i = 1; i < 5; ++i) h.v[i] = f.v[i] + ((1ULL<<52) - 2) - g.v[i];
    feCarry(h); return h;
}
inline Fe feNeg(const Fe& f) { return feSub(feZero(), f); }

// ---- portable 128-bit helpers (MSVC has no 128-bit integer type) ----
// 64x64 -> 128 multiplication via 32-bit halves: plain C++17, identical
// results on GCC, Clang and MSVC (x64/x86/ARM), no intrinsics needed.
struct U128 { uint64_t lo, hi; };
inline U128 mul128(uint64_t a, uint64_t b)
{
    const uint64_t aLo = (uint32_t) a, aHi = a >> 32;
    const uint64_t bLo = (uint32_t) b, bHi = b >> 32;
    const uint64_t p0 = aLo * bLo;
    const uint64_t p1 = aLo * bHi;
    const uint64_t p2 = aHi * bLo;
    const uint64_t p3 = aHi * bHi;
    const uint64_t mid = (p0 >> 32) + (uint32_t) p1 + (uint32_t) p2;
    U128 r;
    r.lo = (mid << 32) | (uint32_t) p0;
    r.hi = p3 + (p1 >> 32) + (p2 >> 32) + (mid >> 32);
    return r;
}
inline U128 add128(U128 x, U128 y)
{
    x.lo += y.lo;
    if (x.lo < y.lo) ++x.hi;
    x.hi += y.hi;
    return x;
}
inline U128 add128(U128 x, uint64_t y)
{
    x.lo += y;
    if (x.lo < y) ++x.hi;
    return x;
}
// 19 * x, for x < 2^115 (always true for the limb products below).
inline U128 mul19(U128 x)
{
    U128 m = mul128(x.lo, 19);
    m.hi += x.hi * 19;
    return m;
}
// x >> 51 as uint64_t, for x < 2^115 (always true for the sums below).
inline uint64_t shr51(U128 x) { return (x.hi << 13) | (x.lo >> 51); }

inline Fe feMul(const Fe& f, const Fe& g)
{
    U128 s0 = add128(mul128(f.v[0], g.v[0]),
                     mul19(add128(add128(mul128(f.v[1], g.v[4]), mul128(f.v[2], g.v[3])),
                                  add128(mul128(f.v[3], g.v[2]), mul128(f.v[4], g.v[1])))));
    U128 s1 = add128(add128(mul128(f.v[0], g.v[1]), mul128(f.v[1], g.v[0])),
                     mul19(add128(add128(mul128(f.v[2], g.v[4]), mul128(f.v[3], g.v[3])),
                                  mul128(f.v[4], g.v[2]))));
    U128 s2 = add128(add128(add128(mul128(f.v[0], g.v[2]), mul128(f.v[1], g.v[1])),
                            mul128(f.v[2], g.v[0])),
                     mul19(add128(mul128(f.v[3], g.v[4]), mul128(f.v[4], g.v[3]))));
    U128 s3 = add128(add128(add128(mul128(f.v[0], g.v[3]), mul128(f.v[1], g.v[2])),
                            add128(mul128(f.v[2], g.v[1]), mul128(f.v[3], g.v[0]))),
                     mul19(mul128(f.v[4], g.v[4])));
    U128 s4 = add128(add128(mul128(f.v[0], g.v[4]), mul128(f.v[1], g.v[3])),
                     add128(add128(mul128(f.v[2], g.v[2]), mul128(f.v[3], g.v[1])),
                            mul128(f.v[4], g.v[0])));
    Fe h;
    uint64_t c;
    c = shr51(s0); h.v[0] = s0.lo & MASK51; s1 = add128(s1, c);
    c = shr51(s1); h.v[1] = s1.lo & MASK51; s2 = add128(s2, c);
    c = shr51(s2); h.v[2] = s2.lo & MASK51; s3 = add128(s3, c);
    c = shr51(s3); h.v[3] = s3.lo & MASK51; s4 = add128(s4, c);
    c = shr51(s4); h.v[4] = s4.lo & MASK51;
    h.v[0] += c * 19;
    feCarry(h);
    return h;
}
inline Fe feSq(const Fe& f) { return feMul(f, f); }

inline Fe fePow(const Fe& base, const uint8_t expLE[32])
{
    Fe r = feOne();
    for (int bit = 254; bit >= 0; --bit)
    {
        r = feSq(r);
        if ((expLE[bit >> 3] >> (bit & 7)) & 1)
            r = feMul(r, base);
    }
    return r;
}
inline Fe feInv(const Fe& f)
{
    static const uint8_t e[32] = {235,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
                                  255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,127};
    return fePow(f, e);
}

inline Fe feFromBytes(const uint8_t s[32])
{
    Fe h = feZero();
    for (int i = 31; i >= 0; --i)
    {
        // h.v[j] < 2^52 here, so h.v[j] * 256 + carry < 2^60: uint64_t is enough.
        uint64_t carry = s[i];
        for (int j = 0; j < 5; ++j)
        {
            uint64_t cur = h.v[j] * 256 + carry;
            h.v[j] = cur & MASK51;
            carry = cur >> 51;
        }
        h.v[0] += carry * 19;
    }
    feCarry(h);
    return h;
}

inline void feToBytes(const Fe& fIn, uint8_t out[32])
{
    Fe h = fIn; feCarry(h); feCarry(h);
    // conditional subtract p (twice max) to canonicalise
    const uint64_t p[5] = {MASK51 - 18, MASK51, MASK51, MASK51, MASK51};
    for (int iter = 0; iter < 2; ++iter)
    {
        uint64_t diff[5]; int borrow = 0;
        for (int i = 0; i < 5; ++i)
        {
            int64_t cur = (int64_t) h.v[i] - (int64_t) p[i] - borrow;
            if (cur < 0) { cur += (int64_t) 1 << 51; borrow = 1; } else borrow = 0;
            diff[i] = (uint64_t)cur;
        }
        if (borrow == 0) { for (int i = 0; i < 5; ++i) h.v[i] = diff[i]; }
        else break;
    }
    // pack radix-2^51 limbs into bytes
    uint64_t words[4] = {0,0,0,0};
    for (int i = 4; i >= 0; --i)
    {
        uint64_t carry = h.v[i];
        for (int j = 0; j < 4; ++j)
        {
            // cur = words[j] * 2^51 + carry, as a portable 128-bit value
            U128 cur{ words[j] << 51, words[j] >> 13 };
            cur = add128(cur, carry);
            words[j] = cur.lo;
            carry = cur.hi;
        }
    }
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 8; ++j)
            out[i*8+j] = (uint8_t)(words[i] >> (8*j));
}

inline bool feEq(const Fe& f, const Fe& g)
{
    uint8_t a[32], b[32]; feToBytes(f, a); feToBytes(g, b);
    return std::memcmp(a, b, 32) == 0;
}
inline bool feIsZero(const Fe& f) { return feEq(f, feZero()); }
inline bool feIsOdd(const Fe& f) { uint8_t b[32]; feToBytes(f, b); return (b[0] & 1) != 0; }

// ============================ points ============================
struct Ge { Fe X, Y, Z, T; };
inline Ge geIdentity() { return Ge{feZero(), feOne(), feOne(), feZero()}; }

inline Ge geAdd(const Ge& P, const Ge& Q)
{
    Fe A = feMul(feSub(P.Y, P.X), feSub(Q.Y, Q.X));
    Fe B = feMul(feAdd(P.Y, P.X), feAdd(Q.Y, Q.X));
    Fe C = feMul(feMul(P.T, Q.T), feD2());
    Fe D = feMul(feMul(P.Z, Q.Z), feAdd(feOne(), feOne()));
    Fe E = feSub(B, A), F = feSub(D, C), G = feAdd(D, C), H = feAdd(B, A);
    return Ge{feMul(E, F), feMul(G, H), feMul(F, G), feMul(E, H)};
}
inline Ge geDouble(const Ge& P)
{
    Fe A = feSq(P.X), B = feSq(P.Y);
    Fe C = feMul(feSq(P.Z), feAdd(feOne(), feOne()));
    Fe D = feNeg(A);
    Fe E = feSub(feSub(feSq(feAdd(P.X, P.Y)), A), B);
    Fe G = feAdd(D, B), F = feSub(G, C), H = feSub(D, B);
    return Ge{feMul(E, F), feMul(G, H), feMul(F, G), feMul(E, H)};
}
inline Ge geScalarMult(const Ge& P, const uint8_t scalarLE[32])
{
    Ge r = geIdentity();
    for (int bit = 254; bit >= 0; --bit)
    {
        r = geDouble(r);
        if ((scalarLE[bit >> 3] >> (bit & 7)) & 1)
            r = geAdd(r, P);
    }
    return r;
}
inline bool geEq(const Ge& P, const Ge& Q)
{
    return feEq(feMul(P.X, Q.Z), feMul(Q.X, P.Z))
        && feEq(feMul(P.Y, Q.Z), feMul(Q.Y, P.Z));
}

inline bool geDecompress(const uint8_t s[32], Ge& out)
{
    uint8_t yb[32]; std::memcpy(yb, s, 32);
    const int sign = (yb[31] >> 7) & 1;
    yb[31] &= 0x7f;
    Fe y = feFromBytes(yb);
    // reject non-canonical y >= p
    { uint8_t chk[32]; feToBytes(y, chk); if (std::memcmp(chk, yb, 32) != 0) return false; }
    Fe y2 = feSq(y);
    Fe u = feSub(y2, feOne());
    Fe v = feAdd(feMul(feD(), y2), feOne());
    // x = u v^3 (u v^7)^((p-5)/8)
    Fe v2 = feSq(v), v3 = feMul(v2, v), v4 = feSq(v2), v7 = feMul(feMul(v4, v2), v);
    static const uint8_t e[32] = {253,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
                                  255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,15};
    Fe x = feMul(feMul(u, v3), fePow(feMul(u, v7), e));
    Fe vx2 = feMul(v, feSq(x));
    if (feEq(vx2, feNeg(u)))
        x = feMul(x, feI());
    else if (!feEq(vx2, u))
        return false;
    if (feIsZero(x) && sign == 1)
        return false;
    if ((feIsOdd(x) ? 1 : 0) != sign)
        x = feNeg(x);
    out = Ge{x, y, feOne(), feMul(x, y)};
    return true;
}

inline void geEncode(const Ge& P, uint8_t out[32])
{
    Fe zi = feInv(P.Z);
    Fe x = feMul(P.X, zi), y = feMul(P.Y, zi);
    feToBytes(y, out);
    if (feIsOdd(x)) out[31] |= 0x80;
}

inline Ge geBase()
{
    uint8_t b[32]; b[0] = 0x58; for (int i = 1; i < 32; ++i) b[i] = 0x66;
    Ge g; geDecompress(b, g); return g;
}

// ===================== scalars mod L =====================
inline const uint8_t* LBytes()
{
    static const uint8_t L[32] = {237,211,245,92,26,99,18,88,214,156,247,162,222,249,222,20,
                                  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,16};
    return L;
}
inline bool scalarLessThanL(const uint8_t s[32])
{
    const uint8_t* L = LBytes();
    for (int i = 31; i >= 0; --i)
    {
        if (s[i] != L[i]) return s[i] < L[i];
    }
    return false; // equal
}
// acc (4x64 limbs, < L) = (acc*2 + bit) mod L
inline void scAccDoubleAdd(uint64_t acc[4], int bit)
{
    uint64_t carry = (uint64_t)bit;
    for (int i = 0; i < 4; ++i)
    {
        uint64_t nc = acc[i] >> 63;
        acc[i] = (acc[i] << 1) | carry;
        carry = nc;
    }
    // if acc >= L, subtract L
    const uint8_t* Lb = LBytes();
    uint64_t L[4];
    for (int i = 0; i < 4; ++i) { L[i] = 0; for (int j = 7; j >= 0; --j) L[i] = (L[i] << 8) | Lb[i*8+j]; }
    bool ge = true;
    for (int i = 3; i >= 0; --i) { if (acc[i] != L[i]) { ge = acc[i] > L[i]; break; } }
    if (ge)
    {
        uint64_t borrow = 0;
        for (int i = 0; i < 4; ++i)
        {
            uint64_t nb = (acc[i] < L[i]) ? 1 : 0;
            uint64_t tmp = acc[i] - L[i];
            if (borrow) { if (tmp == 0) nb = 1; tmp -= 1; }
            acc[i] = tmp;
            borrow = nb;
        }
    }
}
inline void scReduce512(const uint8_t in[64], uint8_t out[32])
{
    uint64_t acc[4] = {0,0,0,0};
    for (int bit = 511; bit >= 0; --bit)
        scAccDoubleAdd(acc, (in[bit >> 3] >> (bit & 7)) & 1);
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 8; ++j)
            out[i*8+j] = (uint8_t)(acc[i] >> (8*j));
}
inline void scMulMod(const uint8_t a[32], const uint8_t b[32], uint8_t out[32])
{
    // 32-bit limb schoolbook: avoids 128-bit overflow of 64x64 products.
    uint32_t aw[8], bw[8], pw[16] = {0};
    for (int i = 0; i < 8; ++i)
    {
        aw[i] = (uint32_t)a[i*4] | ((uint32_t)a[i*4+1] << 8) | ((uint32_t)a[i*4+2] << 16) | ((uint32_t)a[i*4+3] << 24);
        bw[i] = (uint32_t)b[i*4] | ((uint32_t)b[i*4+1] << 8) | ((uint32_t)b[i*4+2] << 16) | ((uint32_t)b[i*4+3] << 24);
    }
    for (int i = 0; i < 8; ++i)
    {
        uint64_t carry = 0;
        for (int j = 0; j < 8; ++j)
        {
            uint64_t cur = (uint64_t)pw[i+j] + (uint64_t)aw[i] * bw[j] + carry;
            pw[i+j] = (uint32_t)cur;
            carry = cur >> 32;
        }
        pw[i+8] = (uint32_t)carry;
    }
    uint8_t prod[64];
    for (int i = 0; i < 16; ++i)
        for (int j = 0; j < 4; ++j)
            prod[i*4+j] = (uint8_t)(pw[i] >> (8*j));
    scReduce512(prod, out);
}
inline void scAddMod(const uint8_t a[32], const uint8_t b[32], uint8_t out[32])
{
    uint8_t sum[64] = {0};
    uint32_t carry = 0;
    for (int i = 0; i < 32; ++i)
    {
        uint32_t cur = (uint32_t) a[i] + b[i] + carry;
        sum[i] = (uint8_t) cur;
        carry = cur >> 8;
    }
    sum[32] = (uint8_t)carry;
    scReduce512(sum, out);
}

// ============================ API ============================
inline bool verify(const uint8_t publicKey[32], const uint8_t* msg, size_t msgLen,
                   const uint8_t signature[64])
{
    if (!scalarLessThanL(signature + 32))
        return false;
    Ge A, R;
    if (!geDecompress(publicKey, A)) return false;
    if (!geDecompress(signature, R)) return false;
    if (geEq(A, geIdentity())) return false;

    std::vector<uint8_t> buf;
    buf.insert(buf.end(), signature, signature + 32);
    buf.insert(buf.end(), publicKey, publicKey + 32);
    buf.insert(buf.end(), msg, msg + msgLen);
    uint8_t hash[64], h[32];
    sha512(buf.data(), buf.size(), hash);
    scReduce512(hash, h);

    Ge lhs = geScalarMult(geBase(), signature + 32);
    Ge rhs = geAdd(R, geScalarMult(A, h));
    return geEq(lhs, rhs);
}
inline bool verify(const uint8_t publicKey[32], const std::string& msg,
                   const uint8_t signature[64])
{
    return verify(publicKey, (const uint8_t*)msg.data(), msg.size(), signature);
}

// --- signing helpers (tests / tooling only; plugin never signs) ---
inline void publicKeyFromSeed(const uint8_t seed[32], uint8_t publicKey[32])
{
    uint8_t h[64]; sha512(seed, 32, h);
    h[0] &= 248; h[31] &= 127; h[31] |= 64;
    Ge A = geScalarMult(geBase(), h);
    geEncode(A, publicKey);
}
inline void sign(const uint8_t seed[32], const uint8_t* msg, size_t msgLen,
                 uint8_t signature[64])
{
    uint8_t h[64]; sha512(seed, 32, h);
    uint8_t a[32]; std::memcpy(a, h, 32);
    a[0] &= 248; a[31] &= 127; a[31] |= 64;
    uint8_t pub[32]; geEncode(geScalarMult(geBase(), a), pub);

    std::vector<uint8_t> rbuf(h + 32, h + 64);
    rbuf.insert(rbuf.end(), msg, msg + msgLen);
    uint8_t rh[64], r[32]; sha512(rbuf.data(), rbuf.size(), rh); scReduce512(rh, r);
    uint8_t Renc[32]; geEncode(geScalarMult(geBase(), r), Renc);

    std::vector<uint8_t> kbuf(Renc, Renc + 32);
    kbuf.insert(kbuf.end(), pub, pub + 32);
    kbuf.insert(kbuf.end(), msg, msg + msgLen);
    uint8_t kh[64], k[32]; sha512(kbuf.data(), kbuf.size(), kh); scReduce512(kh, k);

    uint8_t ka[32], S[32];
    scMulMod(k, a, ka);
    scAddMod(r, ka, S);
    std::memcpy(signature, Renc, 32);
    std::memcpy(signature + 32, S, 32);
}
inline void sign(const uint8_t seed[32], const std::string& msg, uint8_t signature[64])
{
    sign(seed, (const uint8_t*)msg.data(), msg.size(), signature);
}

} // namespace mwtune::ed25519
