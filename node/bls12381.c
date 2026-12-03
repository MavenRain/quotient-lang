/* quotient-lang S10b u2b, u2c (Q-S10b-1 (a)): the BLS12-381 field of the
 * node, own C99 code. bls12381.h gives the types and the sources of the
 * constants. Each value is less than p and in the Montgomery form
 * a * R mod p, R = 2^384. The products use the CIOS method (Koc, Acar and
 * Kaliski 1996): 32 x 32 to 64-bit products in uint64_t, the carry in the
 * high 32 bits. Words are read and written big-endian byte by byte, so
 * the result does not depend on the byte order of the host. */
#include "bls12381.h"
#include "sha256.h"
#include <stddef.h>
#include <stdint.h>

/* The constants. A python3 script wrote them (see bls12381.h). */
const uint32_t bls12381_p_limbs[FP_LIMBS] = {
  0xffffaaabu, 0xb9feffffu, 0xb153ffffu, 0x1eabfffeu, 0xf6b0f624u, 0x6730d2a0u,
  0xf38512bfu, 0x64774b84u, 0x434bacd7u, 0x4b1ba7b6u, 0x397fe69au, 0x1a0111eau
};
const uint32_t bls12381_p_prime = 0xfffcfffdu;
const uint32_t bls12381_r2_limbs[FP_LIMBS] = {
  0x1c341746u, 0xf4df1f34u, 0x09d104f1u, 0x0a76e6a6u, 0x4c95b6d5u, 0x8de5476cu,
  0x939d83c0u, 0x67eb88a9u, 0xb519952du, 0x9a793e85u, 0x92cae3aau, 0x11988fe5u
};
const Fp bls12381_b = {{
  0x000cfff3u, 0xaa270000u, 0xfc34000au, 0x53cc0032u, 0x6b0a807fu, 0x478fe97au,
  0xe6ba24d7u, 0xb1d37ebeu, 0xbf78ab2fu, 0x8ec9733bu, 0x3d83de7eu, 0x09d64551u
}};
const unsigned char bls12381_p[FP_BYTES] = {
  0x1a, 0x01, 0x11, 0xea, 0x39, 0x7f, 0xe6, 0x9a, 0x4b, 0x1b, 0xa7, 0xb6,
  0x43, 0x4b, 0xac, 0xd7, 0x64, 0x77, 0x4b, 0x84, 0xf3, 0x85, 0x12, 0xbf,
  0x67, 0x30, 0xd2, 0xa0, 0xf6, 0xb0, 0xf6, 0x24, 0x1e, 0xab, 0xff, 0xfe,
  0xb1, 0x53, 0xff, 0xff, 0xb9, 0xfe, 0xff, 0xff, 0xff, 0xff, 0xaa, 0xab
};
const unsigned char bls12381_p_minus_2[FP_BYTES] = {
  0x1a, 0x01, 0x11, 0xea, 0x39, 0x7f, 0xe6, 0x9a, 0x4b, 0x1b, 0xa7, 0xb6,
  0x43, 0x4b, 0xac, 0xd7, 0x64, 0x77, 0x4b, 0x84, 0xf3, 0x85, 0x12, 0xbf,
  0x67, 0x30, 0xd2, 0xa0, 0xf6, 0xb0, 0xf6, 0x24, 0x1e, 0xab, 0xff, 0xfe,
  0xb1, 0x53, 0xff, 0xff, 0xb9, 0xfe, 0xff, 0xff, 0xff, 0xff, 0xaa, 0xa9
};
const unsigned char bls12381_p_plus_1_div_4[FP_BYTES] = {
  0x06, 0x80, 0x44, 0x7a, 0x8e, 0x5f, 0xf9, 0xa6, 0x92, 0xc6, 0xe9, 0xed,
  0x90, 0xd2, 0xeb, 0x35, 0xd9, 0x1d, 0xd2, 0xe1, 0x3c, 0xe1, 0x44, 0xaf,
  0xd9, 0xcc, 0x34, 0xa8, 0x3d, 0xac, 0x3d, 0x89, 0x07, 0xaa, 0xff, 0xff,
  0xac, 0x54, 0xff, 0xff, 0xee, 0x7f, 0xbf, 0xff, 0xff, 0xff, 0xea, 0xab
};
const unsigned char bls12381_p_minus_3_div_4[FP_BYTES] = {
  0x06, 0x80, 0x44, 0x7a, 0x8e, 0x5f, 0xf9, 0xa6, 0x92, 0xc6, 0xe9, 0xed,
  0x90, 0xd2, 0xeb, 0x35, 0xd9, 0x1d, 0xd2, 0xe1, 0x3c, 0xe1, 0x44, 0xaf,
  0xd9, 0xcc, 0x34, 0xa8, 0x3d, 0xac, 0x3d, 0x89, 0x07, 0xaa, 0xff, 0xff,
  0xac, 0x54, 0xff, 0xff, 0xee, 0x7f, 0xbf, 0xff, 0xff, 0xff, 0xea, 0xaa
};
const unsigned char bls12381_p_minus_1_div_2[FP_BYTES] = {
  0x0d, 0x00, 0x88, 0xf5, 0x1c, 0xbf, 0xf3, 0x4d, 0x25, 0x8d, 0xd3, 0xdb,
  0x21, 0xa5, 0xd6, 0x6b, 0xb2, 0x3b, 0xa5, 0xc2, 0x79, 0xc2, 0x89, 0x5f,
  0xb3, 0x98, 0x69, 0x50, 0x7b, 0x58, 0x7b, 0x12, 0x0f, 0x55, 0xff, 0xff,
  0x58, 0xa9, 0xff, 0xff, 0xdc, 0xff, 0x7f, 0xff, 0xff, 0xff, 0xd5, 0x55
};

/* R mod p: 1 in the Montgomery form. */
static const Fp fp_r = {{
  0x0002fffdu, 0x76090000u, 0xc40c0002u, 0xebf4000bu, 0x53c758bau, 0x5f489857u,
  0x70525745u, 0x77ce5853u, 0xa256ec6du, 0x5c071a97u, 0xfa80e493u, 0x15f65ec3u
}};
/* 1 as plain limbs: the product of A and this value is the plain value of
 * A. */
static const uint32_t plain_one[FP_LIMBS] = {1u};

/* 12 limbs and the carry (or the borrow) out of the top limb. */
typedef struct {
  uint32_t v[FP_LIMBS];
  uint32_t carry;
} Limbs;

static uint32_t lo32(uint64_t t)
{
  return (uint32_t)t;
}

static uint32_t hi32(uint64_t t)
{
  return (uint32_t)(t >> 32);
}

static Fp fp_of(const uint32_t v[FP_LIMBS])
{
  Fp out;
  int k;
  for (k = 0; k < FP_LIMBS; k++) out.v[k] = v[k];
  return out;
}

/* A + B. carry is 1 when the sum is 2^384 or more. */
static Limbs limbs_add(const uint32_t a[FP_LIMBS], const uint32_t b[FP_LIMBS])
{
  Limbs out;
  uint64_t carry = 0;
  int k;
  for (k = 0; k < FP_LIMBS; k++) {
    uint64_t s = (uint64_t)a[k] + b[k] + carry;
    out.v[k] = lo32(s);
    carry = hi32(s);
  }
  out.carry = lo32(carry);
  return out;
}

/* A - B. carry (the borrow) is 1 when A is less than B. */
static Limbs limbs_sub(const uint32_t a[FP_LIMBS], const uint32_t b[FP_LIMBS])
{
  Limbs out;
  uint64_t borrow = 0;
  int k;
  for (k = 0; k < FP_LIMBS; k++) {
    uint64_t d = (uint64_t)a[k] - b[k] - borrow;
    out.v[k] = lo32(d);
    borrow = hi32(d) != 0;
  }
  out.carry = lo32(borrow);
  return out;
}

/* A * B / R mod p for A and B less than p (CIOS). Before the last
 * subtraction the value is less than 2p. */
static Fp mont_mul(const uint32_t a[FP_LIMBS], const uint32_t b[FP_LIMBS])
{
  uint32_t t[FP_LIMBS + 2] = {0u};
  Limbs d;
  int i;
  int j;
  for (i = 0; i < FP_LIMBS; i++) {
    uint64_t c = 0;
    uint64_t s;
    uint32_t m;
    for (j = 0; j < FP_LIMBS; j++) {
      s = (uint64_t)t[j] + (uint64_t)a[j] * b[i] + c;
      t[j] = lo32(s);
      c = hi32(s);
    }
    s = (uint64_t)t[FP_LIMBS] + c;
    t[FP_LIMBS] = lo32(s);
    t[FP_LIMBS + 1] = hi32(s);
    m = lo32((uint64_t)t[0] * bls12381_p_prime);
    s = (uint64_t)t[0] + (uint64_t)m * bls12381_p_limbs[0];
    c = hi32(s);
    for (j = 1; j < FP_LIMBS; j++) {
      s = (uint64_t)t[j] + (uint64_t)m * bls12381_p_limbs[j] + c;
      t[j - 1] = lo32(s);
      c = hi32(s);
    }
    s = (uint64_t)t[FP_LIMBS] + c;
    t[FP_LIMBS - 1] = lo32(s);
    t[FP_LIMBS] = t[FP_LIMBS + 1] + hi32(s);
  }
  d = limbs_sub(t, bls12381_p_limbs);
  return (t[FP_LIMBS] != 0 || d.carry == 0) ? fp_of(d.v) : fp_of(t);
}

Fp fp_zero(void)
{
  Fp z = {{0u}};
  return z;
}

Fp fp_one(void)
{
  return fp_r;
}

FpFlag fp_from_bytes(const unsigned char in[FP_BYTES])
{
  uint32_t x[FP_LIMBS];
  FpFlag out;
  int k;
  for (k = 0; k < FP_LIMBS; k++) {
    const unsigned char *w = in + FP_BYTES - 4 * (k + 1);
    x[k] = ((uint32_t)w[0] << 24) | ((uint32_t)w[1] << 16) | ((uint32_t)w[2] << 8) | (uint32_t)w[3];
  }
  /* x - p borrows only when x is less than p. */
  out.ok = limbs_sub(x, bls12381_p_limbs).carry != 0;
  out.value = out.ok ? mont_mul(x, bls12381_r2_limbs) : fp_zero();
  return out;
}

FpBytes fp_to_bytes(Fp a)
{
  Fp plain = mont_mul(a.v, plain_one);
  FpBytes out;
  int k;
  for (k = 0; k < FP_LIMBS; k++) {
    uint32_t w = plain.v[k];
    int at = FP_BYTES - 4 * (k + 1);
    out.b[at] = (unsigned char)(w >> 24);
    out.b[at + 1] = (unsigned char)(w >> 16);
    out.b[at + 2] = (unsigned char)(w >> 8);
    out.b[at + 3] = (unsigned char)w;
  }
  return out;
}

Fp fp_add(Fp a, Fp b)
{
  Limbs s = limbs_add(a.v, b.v);
  Limbs d = limbs_sub(s.v, bls12381_p_limbs);
  /* a + b is less than 2p: take a + b - p when it does not borrow. */
  return (s.carry != 0 || d.carry == 0) ? fp_of(d.v) : fp_of(s.v);
}

Fp fp_sub(Fp a, Fp b)
{
  Limbs d = limbs_sub(a.v, b.v);
  Limbs s = limbs_add(d.v, bls12381_p_limbs);
  /* a - b borrows when a is less than b: then add p. */
  return d.carry != 0 ? fp_of(s.v) : fp_of(d.v);
}

Fp fp_neg(Fp a)
{
  return fp_sub(fp_zero(), a);
}

Fp fp_mul(Fp a, Fp b)
{
  return mont_mul(a.v, b.v);
}

Fp fp_sqr(Fp a)
{
  return fp_mul(a, a);
}

Fp fp_pow(Fp a, const unsigned char *e, size_t size)
{
  Fp r = fp_one();
  size_t k;
  int bit;
  for (k = 0; k < size; k++) {
    for (bit = 7; bit >= 0; bit--) {
      r = fp_sqr(r);
      if ((e[k] >> bit) % 2 != 0) r = fp_mul(r, a);
    }
  }
  return r;
}

FpFlag fp_inv(Fp a)
{
  FpFlag out;
  out.value = fp_pow(a, bls12381_p_minus_2, FP_BYTES);
  out.ok = !fp_is_zero(a);
  return out;
}

FpFlag fp_sqrt(Fp a)
{
  FpFlag out;
  out.value = fp_pow(a, bls12381_p_plus_1_div_4, FP_BYTES);
  out.ok = fp_eq(fp_sqr(out.value), a);
  return out;
}

int fp_eq(Fp a, Fp b)
{
  uint32_t diff = 0;
  int k;
  for (k = 0; k < FP_LIMBS; k++) diff |= a.v[k] ^ b.v[k];
  return diff == 0;
}

int fp_is_zero(Fp a)
{
  return fp_eq(a, fp_zero());
}

int fp_sgn0(Fp a)
{
  Fp plain = mont_mul(a.v, plain_one);
  return (int)(plain.v[0] % 2u);
}

/* Fp2 (u2c). */

static Fp2 fp2_of(Fp c0, Fp c1)
{
  Fp2 out;
  out.c0 = c0;
  out.c1 = c1;
  return out;
}

Fp2 fp2_add(Fp2 a, Fp2 b)
{
  return fp2_of(fp_add(a.c0, b.c0), fp_add(a.c1, b.c1));
}

Fp2 fp2_sub(Fp2 a, Fp2 b)
{
  return fp2_of(fp_sub(a.c0, b.c0), fp_sub(a.c1, b.c1));
}

Fp2 fp2_neg(Fp2 a)
{
  return fp2_of(fp_neg(a.c0), fp_neg(a.c1));
}

Fp2 fp2_conj(Fp2 a)
{
  return fp2_of(a.c0, fp_neg(a.c1));
}

/* (a0 + a1 u)(b0 + b1 u) = a0 b0 - a1 b1
 * + ((a0 + a1)(b0 + b1) - a0 b0 - a1 b1) u. */
Fp2 fp2_mul(Fp2 a, Fp2 b)
{
  Fp v0 = fp_mul(a.c0, b.c0);
  Fp v1 = fp_mul(a.c1, b.c1);
  Fp m = fp_mul(fp_add(a.c0, a.c1), fp_add(b.c0, b.c1));
  return fp2_of(fp_sub(v0, v1), fp_sub(fp_sub(m, v0), v1));
}

/* (a0 + a1 u)^2 = (a0 + a1)(a0 - a1) + 2 a0 a1 u. */
Fp2 fp2_sqr(Fp2 a)
{
  Fp m = fp_mul(a.c0, a.c1);
  return fp2_of(fp_mul(fp_add(a.c0, a.c1), fp_sub(a.c0, a.c1)), fp_add(m, m));
}

/* (a0 + a1 u)(1 + u) = a0 - a1 + (a0 + a1) u. */
Fp2 fp2_mul_nr(Fp2 a)
{
  return fp2_of(fp_sub(a.c0, a.c1), fp_add(a.c0, a.c1));
}

/* The norm c0^2 + c1^2 is 0 only for 0 (-1 is not a square in Fp). */
Fp2Flag fp2_inv(Fp2 a)
{
  FpFlag n = fp_inv(fp_add(fp_sqr(a.c0), fp_sqr(a.c1)));
  Fp2Flag out;
  out.value = fp2_of(fp_mul(a.c0, n.value), fp_neg(fp_mul(a.c1, n.value)));
  out.ok = n.ok;
  return out;
}

Fp2 fp2_pow(Fp2 a, const unsigned char *e, size_t size)
{
  Fp2 r = fp2_of(fp_one(), fp_zero());
  size_t k;
  int bit;
  for (k = 0; k < size; k++) {
    for (bit = 7; bit >= 0; bit--) {
      r = fp2_sqr(r);
      if ((e[k] >> bit) % 2 != 0) r = fp2_mul(r, a);
    }
  }
  return r;
}

/* The steps of Q-S10b-10 (a): a1 = a^((p - 3) / 4), alpha = a1^2 a,
 * x0 = a1 a. alpha = -1 gives u x0, else (1 + alpha)^((p - 1) / 2) x0.
 * u (c0 + c1 u) = -c1 + c0 u. */
Fp2Flag fp2_sqrt(Fp2 a)
{
  Fp2 one = fp2_of(fp_one(), fp_zero());
  Fp2 a1 = fp2_pow(a, bls12381_p_minus_3_div_4, FP_BYTES);
  Fp2 alpha = fp2_mul(fp2_sqr(a1), a);
  Fp2 x0 = fp2_mul(a1, a);
  Fp2Flag out;
  out.value = fp2_eq(alpha, fp2_neg(one))
    ? fp2_of(fp_neg(x0.c1), x0.c0)
    : fp2_mul(fp2_pow(fp2_add(one, alpha), bls12381_p_minus_1_div_2, FP_BYTES), x0);
  out.ok = fp2_eq(fp2_sqr(out.value), a);
  return out;
}

int fp2_eq(Fp2 a, Fp2 b)
{
  return fp_eq(a.c0, b.c0) && fp_eq(a.c1, b.c1);
}

int fp2_is_zero(Fp2 a)
{
  return fp_is_zero(a.c0) && fp_is_zero(a.c1);
}

/* sign_0 OR (zero_0 AND sign_1). */
int fp2_sgn0(Fp2 a)
{
  return fp_sgn0(a.c0) || (fp_is_zero(a.c0) && fp_sgn0(a.c1));
}

/* Fp6 (u3b). xi = 1 + u, v^3 = xi (fp2_mul_nr). */

static Fp6 fp6_of(Fp2 c0, Fp2 c1, Fp2 c2)
{
  Fp6 out;
  out.c0 = c0;
  out.c1 = c1;
  out.c2 = c2;
  return out;
}

static Fp2 fp2_0(void)
{
  return fp2_of(fp_zero(), fp_zero());
}

Fp6 fp6_zero(void)
{
  return fp6_of(fp2_0(), fp2_0(), fp2_0());
}

Fp6 fp6_one(void)
{
  return fp6_of(fp2_of(fp_one(), fp_zero()), fp2_0(), fp2_0());
}

Fp6 fp6_add(Fp6 a, Fp6 b)
{
  return fp6_of(fp2_add(a.c0, b.c0), fp2_add(a.c1, b.c1),
                fp2_add(a.c2, b.c2));
}

Fp6 fp6_sub(Fp6 a, Fp6 b)
{
  return fp6_of(fp2_sub(a.c0, b.c0), fp2_sub(a.c1, b.c1),
                fp2_sub(a.c2, b.c2));
}

Fp6 fp6_neg(Fp6 a)
{
  return fp6_of(fp2_neg(a.c0), fp2_neg(a.c1), fp2_neg(a.c2));
}

/* t0 = a0 b0, t1 = a1 b1, t2 = a2 b2;
 * c0 = t0 + xi ((a1 + a2)(b1 + b2) - t1 - t2),
 * c1 = (a0 + a1)(b0 + b1) - t0 - t1 + xi t2,
 * c2 = (a0 + a2)(b0 + b2) - t0 - t2 + t1. */
Fp6 fp6_mul(Fp6 a, Fp6 b)
{
  Fp2 t0 = fp2_mul(a.c0, b.c0);
  Fp2 t1 = fp2_mul(a.c1, b.c1);
  Fp2 t2 = fp2_mul(a.c2, b.c2);
  Fp2 m12 = fp2_mul(fp2_add(a.c1, a.c2), fp2_add(b.c1, b.c2));
  Fp2 m01 = fp2_mul(fp2_add(a.c0, a.c1), fp2_add(b.c0, b.c1));
  Fp2 m02 = fp2_mul(fp2_add(a.c0, a.c2), fp2_add(b.c0, b.c2));
  return fp6_of(fp2_add(t0, fp2_mul_nr(fp2_sub(fp2_sub(m12, t1), t2))),
                fp2_add(fp2_sub(fp2_sub(m01, t0), t1), fp2_mul_nr(t2)),
                fp2_add(fp2_sub(fp2_sub(m02, t0), t2), t1));
}

Fp6 fp6_sqr(Fp6 a)
{
  return fp6_mul(a, a);
}

Fp6 fp6_mul_v(Fp6 a)
{
  return fp6_of(fp2_mul_nr(a.c2), a.c0, a.c1);
}

/* A = a0^2 - xi a1 a2, B = xi a2^2 - a0 a1, C = a1^2 - a0 a2,
 * F = a0 A + xi (a2 B + a1 C), the inverse = (A, B, C) / F.
 * F is 0 only for 0. */
Fp6Flag fp6_inv(Fp6 a)
{
  Fp2 ca = fp2_sub(fp2_sqr(a.c0), fp2_mul_nr(fp2_mul(a.c1, a.c2)));
  Fp2 cb = fp2_sub(fp2_mul_nr(fp2_sqr(a.c2)), fp2_mul(a.c0, a.c1));
  Fp2 cc = fp2_sub(fp2_sqr(a.c1), fp2_mul(a.c0, a.c2));
  Fp2 f = fp2_add(fp2_mul(a.c0, ca),
                  fp2_mul_nr(fp2_add(fp2_mul(a.c2, cb), fp2_mul(a.c1, cc))));
  Fp2Flag n = fp2_inv(f);
  Fp6Flag out;
  out.value = fp6_of(fp2_mul(ca, n.value), fp2_mul(cb, n.value),
                     fp2_mul(cc, n.value));
  out.ok = n.ok;
  return out;
}

int fp6_eq(Fp6 a, Fp6 b)
{
  return fp2_eq(a.c0, b.c0) && fp2_eq(a.c1, b.c1) && fp2_eq(a.c2, b.c2);
}

int fp6_is_zero(Fp6 a)
{
  return fp2_is_zero(a.c0) && fp2_is_zero(a.c1) && fp2_is_zero(a.c2);
}

/* Fp12 (u3b). w^2 = v (fp6_mul_v). */

static Fp12 fp12_of(Fp6 c0, Fp6 c1)
{
  Fp12 out;
  out.c0 = c0;
  out.c1 = c1;
  return out;
}

Fp12 fp12_zero(void)
{
  return fp12_of(fp6_zero(), fp6_zero());
}

Fp12 fp12_one(void)
{
  return fp12_of(fp6_one(), fp6_zero());
}

Fp12 fp12_add(Fp12 a, Fp12 b)
{
  return fp12_of(fp6_add(a.c0, b.c0), fp6_add(a.c1, b.c1));
}

Fp12 fp12_sub(Fp12 a, Fp12 b)
{
  return fp12_of(fp6_sub(a.c0, b.c0), fp6_sub(a.c1, b.c1));
}

Fp12 fp12_neg(Fp12 a)
{
  return fp12_of(fp6_neg(a.c0), fp6_neg(a.c1));
}

/* (a0 + a1 w)(b0 + b1 w) = a0 b0 + v a1 b1
 * + ((a0 + a1)(b0 + b1) - a0 b0 - a1 b1) w. */
Fp12 fp12_mul(Fp12 a, Fp12 b)
{
  Fp6 t0 = fp6_mul(a.c0, b.c0);
  Fp6 t1 = fp6_mul(a.c1, b.c1);
  Fp6 m = fp6_mul(fp6_add(a.c0, a.c1), fp6_add(b.c0, b.c1));
  return fp12_of(fp6_add(t0, fp6_mul_v(t1)), fp6_sub(fp6_sub(m, t0), t1));
}

/* t = a0 a1; (a0 + a1 w)^2 = (a0 + a1)(a0 + v a1) - t - v t + 2 t w. */
Fp12 fp12_sqr(Fp12 a)
{
  Fp6 t = fp6_mul(a.c0, a.c1);
  Fp6 m = fp6_mul(fp6_add(a.c0, a.c1), fp6_add(a.c0, fp6_mul_v(a.c1)));
  return fp12_of(fp6_sub(fp6_sub(m, t), fp6_mul_v(t)), fp6_add(t, t));
}

Fp12 fp12_conj(Fp12 a)
{
  return fp12_of(a.c0, fp6_neg(a.c1));
}

/* The norm c0^2 - v c1^2 is in Fp6 and is 0 only for 0. */
Fp12Flag fp12_inv(Fp12 a)
{
  Fp6Flag n = fp6_inv(fp6_sub(fp6_sqr(a.c0), fp6_mul_v(fp6_sqr(a.c1))));
  Fp12Flag out;
  out.value = fp12_of(fp6_mul(a.c0, n.value), fp6_neg(fp6_mul(a.c1, n.value)));
  out.ok = n.ok;
  return out;
}

Fp12 fp12_pow(Fp12 a, const unsigned char *e, size_t size)
{
  Fp12 r = fp12_one();
  size_t k;
  int bit;
  for (k = 0; k < size; k++) {
    for (bit = 7; bit >= 0; bit--) {
      r = fp12_sqr(r);
      if ((e[k] >> bit) % 2 != 0) r = fp12_mul(r, a);
    }
  }
  return r;
}

int fp12_eq(Fp12 a, Fp12 b)
{
  return fp6_eq(a.c0, b.c0) && fp6_eq(a.c1, b.c1);
}

/* G1 and G2 (u3c). */

const unsigned char bls12381_r[R_BYTES] = {
  0x73, 0xed, 0xa7, 0x53, 0x29, 0x9d, 0x7d, 0x48, 0x33, 0x39, 0xd8, 0x08,
  0x09, 0xa1, 0xd8, 0x05, 0x53, 0xbd, 0xa4, 0x02, 0xff, 0xfe, 0x5b, 0xfe,
  0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x01
};

/* The D.1 base points (S5), uncompressed: x then y; G2: x1, x0, y1, y0. */
static const unsigned char g1_gen_x[FP_BYTES] = {
  0x17, 0xf1, 0xd3, 0xa7, 0x31, 0x97, 0xd7, 0x94, 0x26, 0x95, 0x63, 0x8c,
  0x4f, 0xa9, 0xac, 0x0f, 0xc3, 0x68, 0x8c, 0x4f, 0x97, 0x74, 0xb9, 0x05,
  0xa1, 0x4e, 0x3a, 0x3f, 0x17, 0x1b, 0xac, 0x58, 0x6c, 0x55, 0xe8, 0x3f,
  0xf9, 0x7a, 0x1a, 0xef, 0xfb, 0x3a, 0xf0, 0x0a, 0xdb, 0x22, 0xc6, 0xbb
};
static const unsigned char g1_gen_y[FP_BYTES] = {
  0x08, 0xb3, 0xf4, 0x81, 0xe3, 0xaa, 0xa0, 0xf1, 0xa0, 0x9e, 0x30, 0xed,
  0x74, 0x1d, 0x8a, 0xe4, 0xfc, 0xf5, 0xe0, 0x95, 0xd5, 0xd0, 0x0a, 0xf6,
  0x00, 0xdb, 0x18, 0xcb, 0x2c, 0x04, 0xb3, 0xed, 0xd0, 0x3c, 0xc7, 0x44,
  0xa2, 0x88, 0x8a, 0xe4, 0x0c, 0xaa, 0x23, 0x29, 0x46, 0xc5, 0xe7, 0xe1
};
static const unsigned char g2_gen_x1[FP_BYTES] = {
  0x13, 0xe0, 0x2b, 0x60, 0x52, 0x71, 0x9f, 0x60, 0x7d, 0xac, 0xd3, 0xa0,
  0x88, 0x27, 0x4f, 0x65, 0x59, 0x6b, 0xd0, 0xd0, 0x99, 0x20, 0xb6, 0x1a,
  0xb5, 0xda, 0x61, 0xbb, 0xdc, 0x7f, 0x50, 0x49, 0x33, 0x4c, 0xf1, 0x12,
  0x13, 0x94, 0x5d, 0x57, 0xe5, 0xac, 0x7d, 0x05, 0x5d, 0x04, 0x2b, 0x7e
};
static const unsigned char g2_gen_x0[FP_BYTES] = {
  0x02, 0x4a, 0xa2, 0xb2, 0xf0, 0x8f, 0x0a, 0x91, 0x26, 0x08, 0x05, 0x27,
  0x2d, 0xc5, 0x10, 0x51, 0xc6, 0xe4, 0x7a, 0xd4, 0xfa, 0x40, 0x3b, 0x02,
  0xb4, 0x51, 0x0b, 0x64, 0x7a, 0xe3, 0xd1, 0x77, 0x0b, 0xac, 0x03, 0x26,
  0xa8, 0x05, 0xbb, 0xef, 0xd4, 0x80, 0x56, 0xc8, 0xc1, 0x21, 0xbd, 0xb8
};
static const unsigned char g2_gen_y1[FP_BYTES] = {
  0x06, 0x06, 0xc4, 0xa0, 0x2e, 0xa7, 0x34, 0xcc, 0x32, 0xac, 0xd2, 0xb0,
  0x2b, 0xc2, 0x8b, 0x99, 0xcb, 0x3e, 0x28, 0x7e, 0x85, 0xa7, 0x63, 0xaf,
  0x26, 0x74, 0x92, 0xab, 0x57, 0x2e, 0x99, 0xab, 0x3f, 0x37, 0x0d, 0x27,
  0x5c, 0xec, 0x1d, 0xa1, 0xaa, 0xa9, 0x07, 0x5f, 0xf0, 0x5f, 0x79, 0xbe
};
static const unsigned char g2_gen_y0[FP_BYTES] = {
  0x0c, 0xe5, 0xd5, 0x27, 0x72, 0x7d, 0x6e, 0x11, 0x8c, 0xc9, 0xcd, 0xc6,
  0xda, 0x2e, 0x35, 0x1a, 0xad, 0xfd, 0x9b, 0xaa, 0x8c, 0xbd, 0xd3, 0xa7,
  0x6d, 0x42, 0x9a, 0x69, 0x51, 0x60, 0xd1, 0x2c, 0x92, 0x3a, 0xc9, 0xcc,
  0x3b, 0xac, 0xa2, 0x89, 0xe1, 0x93, 0x54, 0x86, 0x08, 0xb8, 0x28, 0x01
};

static Fp2 fp2_1(void)
{
  return fp2_of(fp_one(), fp_zero());
}

G1 g1_generator(void)
{
  G1 out;
  out.x = fp_from_bytes(g1_gen_x).value;
  out.y = fp_from_bytes(g1_gen_y).value;
  out.z = fp_one();
  return out;
}

G2 g2_generator(void)
{
  G2 out;
  out.x = fp2_of(fp_from_bytes(g2_gen_x0).value,
                 fp_from_bytes(g2_gen_x1).value);
  out.y = fp2_of(fp_from_bytes(g2_gen_y0).value,
                 fp_from_bytes(g2_gen_y1).value);
  out.z = fp2_1();
  return out;
}

/* G1 (u3c). */

G1 g1_identity(void)
{
  G1 out;
  out.x = fp_one();
  out.y = fp_one();
  out.z = fp_zero();
  return out;
}

int g1_is_identity(G1 a)
{
  return fp_is_zero(a.z);
}

G1 g1_neg(G1 a)
{
  G1 out = a;
  out.y = fp_neg(a.y);
  return out;
}

G1 g1_dbl(G1 a)
{
  Fp aa = fp_sqr(a.x);
  Fp bb = fp_sqr(a.y);
  Fp cc = fp_sqr(bb);
  Fp t = fp_sub(fp_sub(fp_sqr(fp_add(a.x, bb)), aa), cc);
  Fp dd = fp_add(t, t);
  Fp ee = fp_add(fp_add(aa, aa), aa);
  Fp ff = fp_sqr(ee);
  Fp c2 = fp_add(cc, cc);
  Fp c4 = fp_add(c2, c2);
  Fp c8 = fp_add(c4, c4);
  G1 out;
  out.x = fp_sub(ff, fp_add(dd, dd));
  out.y = fp_sub(fp_mul(ee, fp_sub(dd, out.x)), c8);
  out.z = fp_mul(fp_add(a.y, a.y), a.z);
  return out;
}

G1 g1_add(G1 a, G1 b)
{
  Fp z1z1, z2z2, u1, u2, s1, s2, h, i, j, rr, v, t;
  G1 out;
  if (g1_is_identity(a)) return b;
  if (g1_is_identity(b)) return a;
  z1z1 = fp_sqr(a.z);
  z2z2 = fp_sqr(b.z);
  u1 = fp_mul(a.x, z2z2);
  u2 = fp_mul(b.x, z1z1);
  s1 = fp_mul(fp_mul(a.y, b.z), z2z2);
  s2 = fp_mul(fp_mul(b.y, a.z), z1z1);
  h = fp_sub(u2, u1);
  if (fp_is_zero(h)) return fp_eq(s1, s2) ? g1_dbl(a) : g1_identity();
  t = fp_add(h, h);
  i = fp_sqr(t);
  j = fp_mul(h, i);
  t = fp_sub(s2, s1);
  rr = fp_add(t, t);
  v = fp_mul(u1, i);
  out.x = fp_sub(fp_sub(fp_sqr(rr), j), fp_add(v, v));
  t = fp_mul(s1, j);
  out.y = fp_sub(fp_mul(rr, fp_sub(v, out.x)), fp_add(t, t));
  t = fp_sqr(fp_add(a.z, b.z));
  out.z = fp_mul(fp_sub(fp_sub(t, z1z1), z2z2), h);
  return out;
}

G1 g1_mul(G1 a, const unsigned char *e, size_t size)
{
  G1 r = g1_identity();
  size_t k;
  int bit;
  for (k = 0; k < size; k++) {
    for (bit = 7; bit >= 0; bit--) {
      r = g1_dbl(r);
      if ((e[k] >> bit) % 2 != 0) r = g1_add(r, a);
    }
  }
  return r;
}

int g1_eq(G1 a, G1 b)
{
  Fp z1z1 = fp_sqr(a.z);
  Fp z2z2 = fp_sqr(b.z);
  Fp s1 = fp_mul(fp_mul(a.y, b.z), z2z2);
  Fp s2 = fp_mul(fp_mul(b.y, a.z), z1z1);
  int ai = g1_is_identity(a);
  int bi = g1_is_identity(b);
  if (ai || bi) return ai && bi;
  return fp_eq(fp_mul(a.x, z2z2), fp_mul(b.x, z1z1)) &&
    fp_eq(s1, s2);
}

G1 g1_to_affine(G1 a)
{
  Fp zi, zi2;
  G1 out;
  if (g1_is_identity(a)) return g1_identity();
  zi = fp_inv(a.z).value;
  zi2 = fp_sqr(zi);
  out.x = fp_mul(a.x, zi2);
  out.y = fp_mul(a.y, fp_mul(zi2, zi));
  out.z = fp_one();
  return out;
}

int g1_on_curve(G1 a)
{
  Fp z2 = fp_sqr(a.z);
  Fp z6 = fp_mul(fp_sqr(z2), z2);
  Fp bz6 = fp_mul(bls12381_b, z6);
  Fp rhs = fp_add(fp_mul(fp_sqr(a.x), a.x), bz6);
  return g1_is_identity(a) || fp_eq(fp_sqr(a.y), rhs);
}

int g1_in_subgroup(G1 a)
{
  return g1_is_identity(g1_mul(a, bls12381_r, R_BYTES));
}

/* G2 (u3c). */

G2 g2_identity(void)
{
  G2 out;
  out.x = fp2_1();
  out.y = fp2_1();
  out.z = fp2_0();
  return out;
}

int g2_is_identity(G2 a)
{
  return fp2_is_zero(a.z);
}

G2 g2_neg(G2 a)
{
  G2 out = a;
  out.y = fp2_neg(a.y);
  return out;
}

G2 g2_dbl(G2 a)
{
  Fp2 aa = fp2_sqr(a.x);
  Fp2 bb = fp2_sqr(a.y);
  Fp2 cc = fp2_sqr(bb);
  Fp2 t = fp2_sub(fp2_sub(fp2_sqr(fp2_add(a.x, bb)), aa), cc);
  Fp2 dd = fp2_add(t, t);
  Fp2 ee = fp2_add(fp2_add(aa, aa), aa);
  Fp2 ff = fp2_sqr(ee);
  Fp2 c2 = fp2_add(cc, cc);
  Fp2 c4 = fp2_add(c2, c2);
  Fp2 c8 = fp2_add(c4, c4);
  G2 out;
  out.x = fp2_sub(ff, fp2_add(dd, dd));
  out.y = fp2_sub(fp2_mul(ee, fp2_sub(dd, out.x)), c8);
  out.z = fp2_mul(fp2_add(a.y, a.y), a.z);
  return out;
}

G2 g2_add(G2 a, G2 b)
{
  Fp2 z1z1, z2z2, u1, u2, s1, s2, h, i, j, rr, v, t;
  G2 out;
  if (g2_is_identity(a)) return b;
  if (g2_is_identity(b)) return a;
  z1z1 = fp2_sqr(a.z);
  z2z2 = fp2_sqr(b.z);
  u1 = fp2_mul(a.x, z2z2);
  u2 = fp2_mul(b.x, z1z1);
  s1 = fp2_mul(fp2_mul(a.y, b.z), z2z2);
  s2 = fp2_mul(fp2_mul(b.y, a.z), z1z1);
  h = fp2_sub(u2, u1);
  if (fp2_is_zero(h)) return fp2_eq(s1, s2) ? g2_dbl(a) : g2_identity();
  t = fp2_add(h, h);
  i = fp2_sqr(t);
  j = fp2_mul(h, i);
  t = fp2_sub(s2, s1);
  rr = fp2_add(t, t);
  v = fp2_mul(u1, i);
  out.x = fp2_sub(fp2_sub(fp2_sqr(rr), j), fp2_add(v, v));
  t = fp2_mul(s1, j);
  out.y = fp2_sub(fp2_mul(rr, fp2_sub(v, out.x)), fp2_add(t, t));
  t = fp2_sqr(fp2_add(a.z, b.z));
  out.z = fp2_mul(fp2_sub(fp2_sub(t, z1z1), z2z2), h);
  return out;
}

G2 g2_mul(G2 a, const unsigned char *e, size_t size)
{
  G2 r = g2_identity();
  size_t k;
  int bit;
  for (k = 0; k < size; k++) {
    for (bit = 7; bit >= 0; bit--) {
      r = g2_dbl(r);
      if ((e[k] >> bit) % 2 != 0) r = g2_add(r, a);
    }
  }
  return r;
}

int g2_eq(G2 a, G2 b)
{
  Fp2 z1z1 = fp2_sqr(a.z);
  Fp2 z2z2 = fp2_sqr(b.z);
  Fp2 s1 = fp2_mul(fp2_mul(a.y, b.z), z2z2);
  Fp2 s2 = fp2_mul(fp2_mul(b.y, a.z), z1z1);
  int ai = g2_is_identity(a);
  int bi = g2_is_identity(b);
  if (ai || bi) return ai && bi;
  return fp2_eq(fp2_mul(a.x, z2z2), fp2_mul(b.x, z1z1)) &&
    fp2_eq(s1, s2);
}

G2 g2_to_affine(G2 a)
{
  Fp2 zi, zi2;
  G2 out;
  if (g2_is_identity(a)) return g2_identity();
  zi = fp2_inv(a.z).value;
  zi2 = fp2_sqr(zi);
  out.x = fp2_mul(a.x, zi2);
  out.y = fp2_mul(a.y, fp2_mul(zi2, zi));
  out.z = fp2_1();
  return out;
}

int g2_on_curve(G2 a)
{
  Fp2 z2 = fp2_sqr(a.z);
  Fp2 z6 = fp2_mul(fp2_sqr(z2), z2);
  Fp2 bz6 = fp2_mul(fp2_of(bls12381_b, bls12381_b), z6);
  Fp2 rhs = fp2_add(fp2_mul(fp2_sqr(a.x), a.x), bz6);
  return g2_is_identity(a) || fp2_eq(fp2_sqr(a.y), rhs);
}

int g2_in_subgroup(G2 a)
{
  return g2_is_identity(g2_mul(a, bls12381_r, R_BYTES));
}

/* Decode and encode (u3d, S5 5.3, S6 Appendix A). */

/* 1 when the N bytes from IN are 0. */
static int bytes_zero(const unsigned char *in, size_t n)
{
  size_t i = 0;
  while (i < n && in[i] == 0) i++;
  return i == n;
}

/* The 48 bytes from IN without the 3 flag bits of byte 0, to Fp. */
static FpFlag fp_of_masked(const unsigned char *in)
{
  unsigned char t[FP_BYTES];
  size_t i;
  for (i = 0; i < FP_BYTES; i++) t[i] = in[i];
  t[0] = (unsigned char)(t[0] % 32);
  return fp_from_bytes(t);
}

/* sign_GF_p (S5 5.3): 1 when the plain value of A is more than
   (p - 1) / 2. */
static int fp_sign_big(Fp a)
{
  FpBytes b = fp_to_bytes(a);
  size_t i = 0;
  while (i < FP_BYTES && b.b[i] == bls12381_p_minus_1_div_2[i]) i++;
  return i < FP_BYTES && b.b[i] > bls12381_p_minus_1_div_2[i];
}

/* sign_GF_p^2 (S5 5.3): the sign of c1, or of c0 when c1 = 0. */
static int fp2_sign_big(Fp2 a)
{
  return fp_is_zero(a.c1) ? fp_sign_big(a.c0) : fp_sign_big(a.c1);
}

static FpFlag g1_x_of(const unsigned char in[G1_BYTES])
{
  return fp_of_masked(in);
}

/* x1 first, then x0 (S5 5.3). */
static Fp2Flag g2_x_of(const unsigned char in[G2_BYTES])
{
  FpFlag x1 = fp_of_masked(in);
  FpFlag x0 = fp_from_bytes(in + FP_BYTES);
  Fp2Flag out;
  out.value = fp2_of(x0.value, x1.value);
  out.ok = x1.ok && x0.ok;
  return out;
}

static G1Bytes g1_x_put(Fp x)
{
  FpBytes b = fp_to_bytes(x);
  G1Bytes out;
  size_t i;
  for (i = 0; i < FP_BYTES; i++) out.b[i] = b.b[i];
  return out;
}

static G2Bytes g2_x_put(Fp2 x)
{
  FpBytes b1 = fp_to_bytes(x.c1);
  FpBytes b0 = fp_to_bytes(x.c0);
  G2Bytes out;
  size_t i;
  for (i = 0; i < FP_BYTES; i++) {
    out.b[i] = b1.b[i];
    out.b[FP_BYTES + i] = b0.b[i];
  }
  return out;
}

/* G1 from the compressed form (S5 5.3, 5.4). */
G1Flag g1_from_bytes(const unsigned char in[G1_BYTES])
{
  int c = in[0] / 128;
  int i = in[0] / 64 % 2;
  int s = in[0] / 32 % 2;
  FpFlag x = g1_x_of(in);
  Fp x3 = fp_mul(fp_sqr(x.value), x.value);
  Fp rhs = fp_add(x3, bls12381_b);
  FpFlag root = fp_sqrt(rhs);
  G1Flag out;
  out.value = g1_identity();
  out.ok = 0;
  if (c == 0) return out;
  if (i == 1) {
    out.ok = in[0] == 0xc0 && bytes_zero(in + 1, G1_BYTES - 1);
    return out;
  }
  if (!x.ok || !root.ok) return out;
  out.value.x = x.value;
  out.value.y = root.value;
  if (fp_sign_big(root.value) != s) out.value.y = fp_neg(root.value);
  out.value.z = fp_one();
  out.ok = 1;
  return out;
}

/* g1_from_bytes, then the subgroup check (S5 5.4). */
G1Flag g1_decode(const unsigned char in[G1_BYTES])
{
  G1Flag out = g1_from_bytes(in);
  if (out.ok && !g1_in_subgroup(out.value)) {
    out.value = g1_identity();
    out.ok = 0;
  }
  return out;
}

/* x, the C bit and the S bit of y; O gives 0xc0 and zeros. */
G1Bytes g1_to_bytes(G1 a)
{
  G1 q = g1_to_affine(a);
  G1Bytes out = g1_x_put(q.x);
  int flags = g1_is_identity(q) ? 0xc0 : 0x80 + 32 * fp_sign_big(q.y);
  if (g1_is_identity(q)) out = g1_x_put(fp_zero());
  out.b[0] = (unsigned char)(out.b[0] + flags);
  return out;
}

/* G2 from the compressed form (S5 5.3, 5.4). */
G2Flag g2_from_bytes(const unsigned char in[G2_BYTES])
{
  int c = in[0] / 128;
  int i = in[0] / 64 % 2;
  int s = in[0] / 32 % 2;
  Fp2Flag x = g2_x_of(in);
  Fp2 x3 = fp2_mul(fp2_sqr(x.value), x.value);
  Fp2 rhs = fp2_add(x3, fp2_of(bls12381_b, bls12381_b));
  Fp2Flag root = fp2_sqrt(rhs);
  G2Flag out;
  out.value = g2_identity();
  out.ok = 0;
  if (c == 0) return out;
  if (i == 1) {
    out.ok = in[0] == 0xc0 && bytes_zero(in + 1, G2_BYTES - 1);
    return out;
  }
  if (!x.ok || !root.ok) return out;
  out.value.x = x.value;
  out.value.y = root.value;
  if (fp2_sign_big(root.value) != s) out.value.y = fp2_neg(root.value);
  out.value.z = fp2_1();
  out.ok = 1;
  return out;
}

/* g2_from_bytes, then the subgroup check (S5 5.4). */
G2Flag g2_decode(const unsigned char in[G2_BYTES])
{
  G2Flag out = g2_from_bytes(in);
  if (out.ok && !g2_in_subgroup(out.value)) {
    out.value = g2_identity();
    out.ok = 0;
  }
  return out;
}

/* x, the C bit and the S bit of y; O gives 0xc0 and zeros. */
G2Bytes g2_to_bytes(G2 a)
{
  G2 q = g2_to_affine(a);
  G2Bytes out = g2_x_put(q.x);
  int flags = g2_is_identity(q) ? 0xc0 : 0x80 + 32 * fp2_sign_big(q.y);
  if (g2_is_identity(q)) out = g2_x_put(fp2_0());
  out.b[0] = (unsigned char)(out.b[0] + flags);
  return out;
}

/* Optimal ate pairing (u4; S7 Appendix A.2, Q-S10b-15 (a), Q-S10b-16 (a),
 * Q-S10b-17 (a)). */

const unsigned char bls12381_chi_abs[CHI_BYTES] = {
  0xd2, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00
};

const unsigned char bls12381_h[H_BYTES] = {
  0x39, 0x6c, 0x8c, 0x00, 0x55, 0x55, 0xe1, 0x56, 0x8c, 0x00, 0xaa, 0xab,
  0x00, 0x00, 0xaa, 0xab
};

/* Frobenius constants (1 + u)^(j * (p - 1) / 6) for j = 1..5 in Montgomery
 * form (derived from p, verified by blstool T7 against fp12_pow). */
static const Fp2 frob_gamma1[5] = {
  /* gamma1[1] = (1 + u)^(1 * (p - 1) / 6) */
  {{{
      0xb319d465u, 0x07089552u, 0xb50a8313u, 0xc6695f92u, 0xd117228fu, 0x97e83cccu,
      0xb2dc29eeu, 0xa35baecau, 0x5daace4du, 0x1ce393eau, 0xb0fb66ebu, 0x08f2220fu
    }},
   {{
      0x4ce5d646u, 0xb2f66aadu, 0xfc497cecu, 0x5842a06bu, 0x2599d394u, 0xcf4895d4u,
      0x40a8e8d0u, 0xc11b9cbau, 0xe5a0de89u, 0x2e3813cbu, 0x88847fafu, 0x110eefdau
    }}},
  /* gamma1[2] = (1 + u)^(2 * (p - 1) / 6) */
  {{{
      0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
      0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u
    }},
   {{
      0x8671f071u, 0xcd03c9e4u, 0x1fcda5d2u, 0x5dab2246u, 0xd3851b95u, 0x587042afu,
      0x01bacb9eu, 0x8eb60ebeu, 0x83d050d2u, 0x03f97d6eu, 0x54638741u, 0x18f02065u
    }}},
  /* gamma1[3] = (1 + u)^(3 * (p - 1) / 6) */
  {{{
      0x5aa30fdau, 0x7bcfa7a2u, 0x2a927e7cu, 0xdc17dec1u, 0x6b4ebef1u, 0x2f088dd8u,
      0xda74d4a7u, 0xd1ca2087u, 0x96cebc1du, 0x2da25966u, 0xbbfd87d2u, 0x0e2b7eedu
    }},
   {{
      0x5aa30fdau, 0x7bcfa7a2u, 0x2a927e7cu, 0xdc17dec1u, 0x6b4ebef1u, 0x2f088dd8u,
      0xda74d4a7u, 0xd1ca2087u, 0x96cebc1du, 0x2da25966u, 0xbbfd87d2u, 0x0e2b7eedu
    }}},
  /* gamma1[4] = (1 + u)^(4 * (p - 1) / 6) */
  {{{
      0x867545c3u, 0x890dc9e4u, 0x3285a5d5u, 0x2af32253u, 0x309b7e2cu, 0x50880866u,
      0x7e881024u, 0xa20d1b8cu, 0xe2db9068u, 0x14e4f04fu, 0x1564853au, 0x14e56d3fu
    }},
   {{
      0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
      0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u
    }}},
  /* gamma1[5] = (1 + u)^(5 * (p - 1) / 6) */
  {{{
      0x0dbce43fu, 0x82d83cf5u, 0xdf9d018fu, 0xa2813e53u, 0x3c65e181u, 0xc6f0caa5u,
      0x8d50fe95u, 0x7525cf52u, 0xf4798a6bu, 0x4a85ed50u, 0x6cf8eebdu, 0x171da0fdu
    }},
   {{
      0xf242c66cu, 0x3726c30au, 0xd1b6fe70u, 0x7c2ac1aau, 0xba4b14a2u, 0xa04007fbu,
      0x66341429u, 0xef517c32u, 0x4ed2226bu, 0x0095ba65u, 0xcc86f7ddu, 0x02e370ecu
    }}}
};

/* a^p in Fp12: conjugate each Fp2 slot and scale by frob_gamma1. */
Fp12 fp12_frob1(Fp12 a)
{
  Fp6 c0 = fp6_of(fp2_conj(a.c0.c0),
                  fp2_mul(fp2_conj(a.c0.c1), frob_gamma1[1]),
                  fp2_mul(fp2_conj(a.c0.c2), frob_gamma1[3]));
  Fp6 c1 = fp6_of(fp2_mul(fp2_conj(a.c1.c0), frob_gamma1[0]),
                  fp2_mul(fp2_conj(a.c1.c1), frob_gamma1[2]),
                  fp2_mul(fp2_conj(a.c1.c2), frob_gamma1[4]));
  return fp12_of(c0, c1);
}

/* a^(p^2) in Fp12. */
Fp12 fp12_frob2(Fp12 a)
{
  return fp12_frob1(fp12_frob1(a));
}

static Fp2 fp2_scale_fp(Fp2 a, Fp s)
{
  return fp2_of(fp_mul(a.c0, s), fp_mul(a.c1, s));
}

/* Double *t (dbl-2009-l) and return the twisted tangent line at affine p
 * in Fp12 slots (c0.c0, c0.c1, c1.c1) (Q-S10b-16 (a)). */
static Fp12 miller_dbl_step(G2 *t, G1 p)
{
  Fp2 x = t->x;
  Fp2 y = t->y;
  Fp2 z = t->z;
  Fp2 zz = fp2_sqr(z);
  Fp2 aa = fp2_sqr(x);
  Fp2 bb = fp2_sqr(y);
  Fp2 cc = fp2_sqr(bb);
  Fp2 d0 = fp2_sub(fp2_sub(fp2_sqr(fp2_add(x, bb)), aa), cc);
  Fp2 dd = fp2_add(d0, d0);
  Fp2 ee = fp2_add(fp2_add(aa, aa), aa);
  Fp2 ff = fp2_sqr(ee);
  Fp2 c2 = fp2_add(cc, cc);
  Fp2 c4 = fp2_add(c2, c2);
  Fp2 c8 = fp2_add(c4, c4);
  Fp2 yz = fp2_mul(y, z);
  Fp2 z3 = fp2_add(yz, yz);
  Fp2 x3 = fp2_sub(ff, fp2_add(dd, dd));
  Fp2 y3 = fp2_sub(fp2_mul(ee, fp2_sub(dd, x3)), c8);
  Fp2 c00 = fp2_sub(fp2_add(bb, bb), fp2_mul(ee, x));
  Fp2 c01 = fp2_scale_fp(fp2_mul(ee, zz), p.x);
  Fp2 c11 = fp2_neg(fp2_scale_fp(fp2_mul(z3, zz), p.y));
  t->x = x3;
  t->y = y3;
  t->z = z3;
  return fp12_of(fp6_of(c00, c01, fp2_0()), fp6_of(fp2_0(), c11, fp2_0()));
}

/* Add affine q to Jacobian *t (add-2007-bl with Z2 = 1) and return the
 * twisted secant line at affine p in Fp12 slots (c0.c0, c0.c1, c1.c1). */
static Fp12 miller_add_step(G2 *t, G2 q, G1 p)
{
  Fp2 x1 = t->x;
  Fp2 y1 = t->y;
  Fp2 z1 = t->z;
  Fp2 z1z1 = fp2_sqr(z1);
  Fp2 u2 = fp2_mul(q.x, z1z1);
  Fp2 s2 = fp2_mul(q.y, fp2_mul(z1, z1z1));
  Fp2 h = fp2_sub(u2, x1);
  Fp2 hh = fp2_sqr(h);
  Fp2 ii = fp2_add(hh, hh);
  Fp2 jj;
  Fp2 rs = fp2_sub(s2, y1);
  Fp2 vv;
  Fp2 y1j;
  Fp2 z1h = fp2_mul(z1, h);
  Fp2 z3 = fp2_add(z1h, z1h);
  Fp2 x3;
  Fp2 y3;
  Fp2 c00;
  Fp2 c01;
  Fp2 c11;
  ii = fp2_add(ii, ii);
  jj = fp2_mul(h, ii);
  rs = fp2_add(rs, rs);
  vv = fp2_mul(x1, ii);
  x3 = fp2_sub(fp2_sub(fp2_sqr(rs), jj), fp2_add(vv, vv));
  y1j = fp2_mul(y1, jj);
  y3 = fp2_sub(fp2_mul(rs, fp2_sub(vv, x3)), fp2_add(y1j, y1j));
  c00 = fp2_sub(fp2_mul(z3, q.y), fp2_mul(rs, q.x));
  c01 = fp2_scale_fp(rs, p.x);
  c11 = fp2_neg(fp2_scale_fp(z3, p.y));
  t->x = x3;
  t->y = y3;
  t->z = z3;
  return fp12_of(fp6_of(c00, c01, fp2_0()), fp6_of(fp2_0(), c11, fp2_0()));
}

/* Optimal ate Miller loop over chi = -0xd201000000010000 (S7 A.2). */
Fp12 bls12381_miller_loop(G1 p, G2 q)
{
  G1 pa;
  G2 qa;
  G2 t;
  Fp12 f;
  int i;
  if (g1_is_identity(p) || g2_is_identity(q)) return fp12_one();
  pa = g1_to_affine(p);
  qa = g2_neg(g2_to_affine(q));
  t = qa;
  f = fp12_one();
  /* Bit 63 is the top set bit (c_63 = -1); step from bit 62 down to 0. */
  for (i = 62; i >= 0; i--) {
    int byte_i = 7 - i / 8;
    int bit_i = i % 8;
    f = fp12_mul(fp12_sqr(f), miller_dbl_step(&t, pa));
    if ((bls12381_chi_abs[byte_i] >> bit_i) % 2 != 0) {
      f = fp12_mul(f, miller_add_step(&t, qa, pa));
    }
  }
  return f;
}

/* x^chi in the cyclotomic subgroup where x^-1 = conj(x) (chi < 0). */
static Fp12 fp12_pow_chi(Fp12 x)
{
  return fp12_conj(fp12_pow(x, bls12381_chi_abs, CHI_BYTES));
}

/* Exact final exponentiation f^((p^12 - 1) / r) (S7 A.2, Q-S10b-15 (a)).
 * Easy part: f^((p^6 - 1)(p^2 + 1)).
 * Hard part: (p^4 - p^2 + 1) / r = h * (p + chi) * (p^2 + chi^2 - 1) + 1. */
Fp12 bls12381_final_exp(Fp12 f)
{
  Fp12Flag inv = fp12_inv(f);
  Fp12 f1;
  Fp12 m;
  Fp12 t0;
  Fp12 t1;
  Fp12 t2;
  if (!inv.ok) return fp12_zero();
  f1 = fp12_mul(fp12_conj(f), inv.value);
  m = fp12_mul(fp12_frob2(f1), f1);
  t0 = fp12_mul(fp12_frob1(m), fp12_pow_chi(m));
  t1 = fp12_mul(fp12_mul(fp12_pow_chi(fp12_pow_chi(t0)), fp12_frob2(t0)),
                fp12_conj(t0));
  t2 = fp12_pow(t1, bls12381_h, H_BYTES);
  return fp12_mul(t2, m);
}

/* Optimal ate pairing e(p, q); O gives 1 (S7 2.2, A.2). */
Fp12 bls12381_pairing(G1 p, G2 q)
{
  if (g1_is_identity(p) || g2_is_identity(q)) return fp12_one();
  return bls12381_final_exp(bls12381_miller_loop(p, q));
}

/* Hash-to-curve G2 (u5; S8 RFC 9380, Q-S10b-19 (a), Q-S10b-20 (a),
 * Q-S10b-21 (a)). */

const unsigned char bls12381_h_eff[H_EFF_BYTES] = {
  0x0b, 0xc6, 0x9f, 0x08, 0xf2, 0xee, 0x75, 0xb3, 0x58, 0x4c, 0x6a, 0x0e,
  0xa9, 0x1b, 0x35, 0x28, 0x88, 0xe2, 0xa8, 0xe9, 0x14, 0x5a, 0xd7, 0x68,
  0x99, 0x86, 0xff, 0x03, 0x15, 0x08, 0xff, 0xe1, 0x32, 0x9c, 0x2f, 0x17,
  0x87, 0x31, 0xdb, 0x95, 0x6d, 0x82, 0xbf, 0x01, 0x5d, 0x12, 0x12, 0xb0,
  0x2e, 0xc0, 0xec, 0x69, 0xd7, 0x47, 0x7c, 0x1a, 0xe9, 0x54, 0xcb, 0xc0,
  0x66, 0x89, 0xf6, 0xa3, 0x59, 0x89, 0x4c, 0x0a, 0xde, 0xbb, 0xf6, 0xb4,
  0xe8, 0x02, 0x00, 0x05, 0xaa, 0xa9, 0x55, 0x51
};

static const Fp2 sswu_z = {{
  0xfff9555cu, 0x87ebffffu, 0xda8ffffau, 0x656fffe5u, 0x45d33ad2u, 0x0fd07493u,
  0x066576f4u, 0xd951e663u, 0x41e980d3u, 0xde291a3du, 0x7dfe040du, 0x0815664cu
  },
  {
  0xfffcaaaeu, 0x43f5ffffu, 0xed47fffdu, 0x32b7fff2u, 0xa2e99d69u, 0x07e83a49u,
  0x8332bb7au, 0xeca8f331u, 0xa0f4c069u, 0xef148d1eu, 0x3eff0206u, 0x040ab326u
}};
static const Fp2 sswu_a = {{
  0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
  0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u
  },
  {
  0x03135242u, 0xe53a0000u, 0xdef80285u, 0x01080c0fu, 0xe340f6bdu, 0xe7889edbu,
  0x26310601u, 0x0b513751u, 0x17c744abu, 0x02d69857u, 0x79ea5467u, 0x1220b4e9u
}};
static const Fp2 sswu_b = {{
  0x0cf89db2u, 0x22ea0000u, 0x71380aa4u, 0x6ec832dfu, 0x3db5a66eu, 0x6e1b9440u,
  0xa79473bau, 0x75bf3c53u, 0x412c0a34u, 0x3dd3a569u, 0x74dc4fd1u, 0x125cdb5eu
  },
  {
  0x0cf89db2u, 0x22ea0000u, 0x71380aa4u, 0x6ec832dfu, 0x3db5a66eu, 0x6e1b9440u,
  0xa79473bau, 0x75bf3c53u, 0x412c0a34u, 0x3dd3a569u, 0x74dc4fd1u, 0x125cdb5eu
}};
static const Fp2 sswu_neg_b_div_a = {{
  0x55474fb3u, 0x903c5555u, 0xce451105u, 0x5f98cc95u, 0xefe0fadeu, 0x9f8e582eu,
  0xaebbd062u, 0xc68946b6u, 0x0ee6de53u, 0x467a4ad1u, 0x83e23a05u, 0x0e7146f4u
  },
  {
  0xaab85af8u, 0x29c2aaaau, 0xe30eeefau, 0xbf133368u, 0x06cffb45u, 0xc7a27a72u,
  0x44c9425cu, 0x9dee04ceu, 0x3464ce83u, 0x04a15ce5u, 0xb59dac95u, 0x0b8fcaf5u
}};
static const Fp2 sswu_b_div_za = {{
  0x44414324u, 0xf2d84444u, 0x93a69d00u, 0x2585c283u, 0x5d972c42u, 0x5dd35cd0u,
  0x4ea89b53u, 0xfd963b74u, 0x91c1fa91u, 0x07f5d9fdu, 0x3ce062c4u, 0x127db28au
  },
  {
  0x333b3695u, 0x55743333u, 0x590828fcu, 0xeb72b871u, 0xcb4d5da5u, 0x1c186171u,
  0xee956644u, 0x34a33031u, 0x149d16d0u, 0xc971692au, 0xf5de8b82u, 0x168a1e1fu
}};
static const Fp2 g2_psi_c1 = {{
  0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
  0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u
  },
  {
  0x867545c3u, 0x890dc9e4u, 0x3285a5d5u, 0x2af32253u, 0x309b7e2cu, 0x50880866u,
  0x7e881024u, 0xa20d1b8cu, 0xe2db9068u, 0x14e4f04fu, 0x1564853au, 0x14e56d3fu
}};
static const Fp2 g2_psi_c2 = {{
  0xa55c9ad1u, 0x3e2f585du, 0x86c18183u, 0x4294213du, 0x8b623732u, 0x382844c8u,
  0x19103e18u, 0x92ad2afdu, 0xac7cf0b9u, 0x1d794e4fu, 0x7d825ec8u, 0x0bd592fcu
  },
  {
  0x5aa30fdau, 0x7bcfa7a2u, 0x2a927e7cu, 0xdc17dec1u, 0x6b4ebef1u, 0x2f088dd8u,
  0xda74d4a7u, 0xd1ca2087u, 0x96cebc1du, 0x2da25966u, 0xbbfd87d2u, 0x0e2b7eedu
}};
static const Fp2 iso_x_num[4] = {
  /* k_(1,0) */
  {{{
      0x1ce05e62u, 0x47f671c7u, 0x1206393eu, 0x06dd5707u, 0xf3fd71a2u, 0x7c80cd2au,
      0x9e6cd062u, 0x048103eau, 0xc8d037f6u, 0xc54516acu, 0x0920ea41u, 0x13808f55u
    }},
   {{
      0x1ce05e62u, 0x47f671c7u, 0x1206393eu, 0x06dd5707u, 0xf3fd71a2u, 0x7c80cd2au,
      0x9e6cd062u, 0x048103eau, 0xc8d037f6u, 0xc54516acu, 0x0920ea41u, 0x13808f55u
    }}},
  /* k_(1,1) */
  {{{
      0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
      0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u
    }},
   {{
      0x554c71d0u, 0x5fe55555u, 0x236aaaa3u, 0x873fffddu, 0xb26ef918u, 0x6a6b4619u,
      0x08874945u, 0x21c28884u, 0x028cabc5u, 0x2836cda7u, 0xa7fd5abdu, 0x0ac73310u
    }}},
  /* k_(1,2) */
  {{{
      0x555971c3u, 0x0a0c5555u, 0x1f9eaaaeu, 0xdb0c0010u, 0x1d797997u, 0xb1fb2f94u,
      0xef416e1cu, 0xd3960742u, 0xc20556f4u, 0xb70040e2u, 0xe581393bu, 0x149d7861u
    }},
   {{
      0xaaa638e8u, 0xaff2aaaau, 0x91b55551u, 0x439fffeeu, 0xd9377c8cu, 0xb535a30cu,
      0x0443a4a2u, 0x90e14442u, 0x814655e2u, 0x941b66d3u, 0x53fead5eu, 0x05639988u
    }}},
  /* k_(1,3) */
  {{{
      0x71c725edu, 0x40aac71cu, 0x7a84e38eu, 0x19095555u, 0x8f41abc3u, 0xd817050au,
      0xc87f6fb1u, 0xd86485d4u, 0xf885d059u, 0x696eb479u, 0x328002d2u, 0x198e1a74u
    }},
   {{
      0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
      0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u
    }}}
};
static const Fp2 iso_x_den[2] = {
  /* k_(2,0) */
  {{{
      0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
      0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u
    }},
   {{
      0xff13ab97u, 0x1f3affffu, 0x1da3ff3eu, 0xf25bfc61u, 0x3819b208u, 0xca3757cbu,
      0x6f8cec18u, 0x3e642736u, 0x6095b089u, 0x03977bc8u, 0x3f39a952u, 0x04f69db1u
    }}},
  /* k_(2,1) */
  {{{
      0x0027552eu, 0x44760000u, 0x43480020u, 0xdcb8009au, 0x4a6e8b59u, 0x6f7ee9ceu,
      0xc0a95bc6u, 0xb10330b7u, 0xfb1e54b7u, 0x6140b1fcu, 0x7f0bb4e1u, 0x0381be09u
    }},
   {{
      0xffd8557du, 0x7588ffffu, 0x6e0bffdfu, 0x41f3ff64u, 0xac426acau, 0xf7b1e8d2u,
      0x32dbb6f8u, 0xb3741acdu, 0x482d581fu, 0xe9daf5b9u, 0xba7431b8u, 0x167f53e0u
    }}}
};
static const Fp2 iso_y_num[4] = {
  /* k_(3,0) */
  {{{
      0xbdfc77beu, 0x96d8f684u, 0x3b66d0e2u, 0xb530e4f4u, 0x379652fdu, 0x184a88ffu,
      0xfae804e1u, 0x57cb23ecu, 0xada3eba9u, 0x0fd2e39eu, 0x31c5d5c3u, 0x08c8055eu
    }},
   {{
      0xbdfc77beu, 0x96d8f684u, 0x3b66d0e2u, 0xb530e4f4u, 0x379652fdu, 0x184a88ffu,
      0xfae804e1u, 0x57cb23ecu, 0xada3eba9u, 0x0fd2e39eu, 0x31c5d5c3u, 0x08c8055eu
    }}},
  /* k_(3,1) */
  {{{
      0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
      0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u
    }},
   {{
      0x1c91b406u, 0xbf0a71c7u, 0x8b7638fdu, 0x4d6d55d2u, 0x5f205aeeu, 0x9d82f98eu,
      0x1d1a18d5u, 0xa27aa27bu, 0xd2938e86u, 0x02c3b2b2u, 0x0b09807fu, 0x0c7d1342u
    }}},
  /* k_(3,2) */
  {{{
      0x55531c74u, 0xd7f95555u, 0x48daaaa8u, 0x21cffff7u, 0x6c9bbe46u, 0x5a9ad186u,
      0x0221d251u, 0x4870a221u, 0xc0a32af1u, 0x4a0db369u, 0x29ff56afu, 0x02b1ccc4u
    }},
   {{
      0xaaac8e37u, 0xe205aaaau, 0x68795556u, 0xfcdc0007u, 0x8a1537ddu, 0x0c96011au,
      0xf163406eu, 0x1c06a963u, 0x82a881e6u, 0x010df44cu, 0x0f808febu, 0x174f4526u
    }}},
  /* k_(3,3) */
  {{{
      0x2f67f35cu, 0xa470bda1u, 0x3327b425u, 0xc0fe38e2u, 0xc6f0678du, 0xc9d3d0f2u,
      0x5b5a982eu, 0x1c55c993u, 0xf0746764u, 0x27f6c0e2u, 0x28aa9054u, 0x117c5e6eu
    }},
   {{
      0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
      0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u
    }}}
};
static const Fp2 iso_y_den[3] = {
  /* k_(4,0) */
  {{{
      0xfa765adfu, 0x0162ffffu, 0x0083fb75u, 0x8f7bea48u, 0x59e93611u, 0x561b3c22u,
      0xa9c875d5u, 0x11e19fc1u, 0x00367660u, 0xca713efcu, 0x41da1151u, 0x03c6a03du
    }},
   {{
      0xfa765adfu, 0x0162ffffu, 0x0083fb75u, 0x8f7bea48u, 0x59e93611u, 0x561b3c22u,
      0xa9c875d5u, 0x11e19fc1u, 0x00367660u, 0xca713efcu, 0x41da1151u, 0x03c6a03du
    }}},
  /* k_(4,1) */
  {{{
      0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
      0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u
    }},
   {{
      0xfd3b02c5u, 0x5db0ffffu, 0x58ebfdbau, 0xd713f523u, 0xa84d161au, 0x5ea60761u,
      0x4ea6c44au, 0xbb2c75a3u, 0x21c1119bu, 0x0ac67359u, 0xbdacfbf6u, 0x0ee3d913u
    }}},
  /* k_(4,2) */
  {{{
      0x003affc5u, 0x66b10000u, 0x64ec0030u, 0xcb1400e7u, 0x6fa5d106u, 0xa73e5eb5u,
      0xa0fe09a9u, 0x8984c913u, 0x78ad7f13u, 0x11e10afbu, 0x3e918f52u, 0x05429d0eu
    }},
   {{
      0xffc4aae6u, 0x534dffffu, 0x4c67ffcfu, 0x5397ff17u, 0x870b251du, 0xbff273ebu,
      0x52870915u, 0xdaf28271u, 0xca9e2dc3u, 0x393a9cbau, 0xfaee5748u, 0x14be74dbu
    }}}
};

/* Streaming SHA-256 helper on the exported sha256_initial and
 * sha256_compress of node/sha256.h (zero malloc, arbitrary input length). */
typedef struct {
  uint32_t state[8];
  unsigned char buf[64];
  size_t fill;
  uint64_t total;
} Sha256Ctx;

static void sha256_ctx_init(Sha256Ctx *ctx)
{
  sha256_initial(ctx->state);
  ctx->fill = 0;
  ctx->total = 0;
}

static void sha256_ctx_update(Sha256Ctx *ctx, const unsigned char *data,
                              size_t size)
{
  size_t i = 0;
  ctx->total += (uint64_t)size;
  while (i < size) {
    ctx->buf[ctx->fill++] = data[i++];
    if (ctx->fill == 64u) {
      sha256_compress(ctx->state, ctx->buf);
      ctx->fill = 0;
    }
  }
}

static void sha256_ctx_final(Sha256Ctx *ctx, unsigned char digest[32])
{
  uint64_t bits = ctx->total * 8u;
  size_t i;
  ctx->buf[ctx->fill++] = 0x80u;
  for (i = ctx->fill; i < 64u; i++) ctx->buf[i] = 0u;
  if (ctx->fill + 8u > 64u) {
    sha256_compress(ctx->state, ctx->buf);
    for (i = 0; i < 64u; i++) ctx->buf[i] = 0u;
  }
  for (i = 0; i < 8u; i++) {
    ctx->buf[63u - i] = (unsigned char)(bits >> (8u * i));
  }
  sha256_compress(ctx->state, ctx->buf);
  for (i = 0; i < 32u; i++) {
    digest[i] = (unsigned char)(ctx->state[i / 4u] >> (24u - 8u * (i % 4u)));
  }
}

/* RFC 9380 section 5.3.1 and 5.3.3 (Q-S10b-21 (a)). */
int bls12381_expand_message_xmd(const unsigned char *msg, size_t msg_len,
                                const unsigned char *dst, size_t dst_len,
                                unsigned char *out, size_t out_len)
{
  unsigned char dst_prime[256];
  unsigned char z_pad[64];
  unsigned char lib_zero[3];
  unsigned char b0[32];
  unsigned char bi[32];
  unsigned char xbuf[32];
  Sha256Ctx ctx;
  size_t eff_len;
  size_t ell;
  size_t done;
  size_t i;
  if (dst == NULL || dst_len == 0) return 0;
  if (msg_len > 0 && msg == NULL) return 0;
  if (out_len > 0 && out == NULL) return 0;
  if (out_len > 255u * 32u) return 0;
  if (out_len == 0) return 1;
  if (dst_len > 255u) {
    static const unsigned char prefix[18] = "H2C-OVERSIZE-DST-";
    sha256_ctx_init(&ctx);
    sha256_ctx_update(&ctx, prefix, 17u);
    sha256_ctx_update(&ctx, dst, dst_len);
    sha256_ctx_final(&ctx, dst_prime);
    eff_len = 32u;
  } else {
    for (i = 0; i < dst_len; i++) dst_prime[i] = dst[i];
    eff_len = dst_len;
  }
  dst_prime[eff_len] = (unsigned char)eff_len;
  for (i = 0; i < 64u; i++) z_pad[i] = 0u;
  lib_zero[0] = (unsigned char)(out_len >> 8);
  lib_zero[1] = (unsigned char)(out_len & 0xffu);
  lib_zero[2] = 0u;
  sha256_ctx_init(&ctx);
  sha256_ctx_update(&ctx, z_pad, 64u);
  sha256_ctx_update(&ctx, msg, msg_len);
  sha256_ctx_update(&ctx, lib_zero, 3u);
  sha256_ctx_update(&ctx, dst_prime, eff_len + 1u);
  sha256_ctx_final(&ctx, b0);
  ell = (out_len + 31u) / 32u;
  done = 0;
  for (i = 1u; i <= ell; i++) {
    unsigned char ctr = (unsigned char)i;
    size_t take;
    size_t j;
    sha256_ctx_init(&ctx);
    if (i == 1u) {
      sha256_ctx_update(&ctx, b0, 32u);
    } else {
      for (j = 0; j < 32u; j++) xbuf[j] = (unsigned char)(b0[j] ^ bi[j]);
      sha256_ctx_update(&ctx, xbuf, 32u);
    }
    sha256_ctx_update(&ctx, &ctr, 1u);
    sha256_ctx_update(&ctx, dst_prime, eff_len + 1u);
    sha256_ctx_final(&ctx, bi);
    take = out_len - done;
    if (take > 32u) take = 32u;
    for (j = 0; j < take; j++) out[done + j] = bi[j];
    done += take;
  }
  return 1;
}

/* Reduce a 64-byte big-endian unsigned integer mod p via 32+32 split:
 * OS2IP(tv) mod p = hi * 2^256 + lo mod p (both halves < 2^256 < p). */
static Fp fp_from_64_bytes(const unsigned char tv[64])
{
  unsigned char buf[FP_BYTES];
  Fp two256;
  Fp hi;
  Fp lo;
  size_t i;
  for (i = 0; i < FP_BYTES; i++) buf[i] = 0u;
  buf[15] = 1u;
  two256 = fp_from_bytes(buf).value;
  buf[15] = 0u;
  for (i = 0; i < 32u; i++) buf[16u + i] = tv[i];
  hi = fp_from_bytes(buf).value;
  for (i = 0; i < 32u; i++) buf[16u + i] = tv[32u + i];
  lo = fp_from_bytes(buf).value;
  return fp_add(fp_mul(hi, two256), lo);
}

/* RFC 9380 section 5.2 and 8.8.2 (count = 2, m = 2, L = 64). */
int bls12381_hash_to_field_g2(const unsigned char *msg, size_t msg_len,
                              const unsigned char *dst, size_t dst_len,
                              Fp2 out[2])
{
  unsigned char uniform[256];
  if (out == NULL) return 0;
  if (!bls12381_expand_message_xmd(msg, msg_len, dst, dst_len, uniform, 256u)) {
    return 0;
  }
  out[0].c0 = fp_from_64_bytes(uniform);
  out[0].c1 = fp_from_64_bytes(uniform + 64u);
  out[1].c0 = fp_from_64_bytes(uniform + 128u);
  out[1].c1 = fp_from_64_bytes(uniform + 192u);
  return 1;
}

/* Direct RFC 9380 section 6.6.2 SSWU on E prime: y'^2 = x'^3 + A'*x' + B'
 * (Q-S10b-19 (a), verify-only Q-S10b-4 (a)). */
static G2 sswu_g2_iso(Fp2 u)
{
  Fp2 u2 = fp2_sqr(u);
  Fp2 zu2 = fp2_mul(sswu_z, u2);
  Fp2 z2u4 = fp2_sqr(zu2);
  Fp2Flag inv = fp2_inv(fp2_add(z2u4, zu2));
  Fp2 one = fp2_of(fp_one(), fp_zero());
  Fp2 x1;
  Fp2 x2;
  Fp2 gx1;
  Fp2 gx2;
  Fp2Flag r1;
  Fp2Flag r2;
  Fp2 x;
  Fp2 y;
  G2 out;
  if (!inv.ok) {
    x1 = sswu_b_div_za;
  } else {
    x1 = fp2_mul(sswu_neg_b_div_a, fp2_add(one, inv.value));
  }
  gx1 = fp2_add(fp2_add(fp2_mul(fp2_sqr(x1), x1), fp2_mul(sswu_a, x1)), sswu_b);
  x2 = fp2_mul(zu2, x1);
  gx2 = fp2_add(fp2_add(fp2_mul(fp2_sqr(x2), x2), fp2_mul(sswu_a, x2)), sswu_b);
  r1 = fp2_sqrt(gx1);
  if (r1.ok) {
    x = x1;
    y = r1.value;
  } else {
    r2 = fp2_sqrt(gx2);
    x = x2;
    y = r2.value;
  }
  if (fp2_sgn0(u) != fp2_sgn0(y)) y = fp2_neg(y);
  out.x = x;
  out.y = y;
  out.z = one;
  return out;
}

/* 3-isogeny map from E prime to E: y^2 = x^3 + 4*(1 + u) (S8 Appendix E.3). */
static G2 iso_map_g2(G2 q)
{
  Fp2 xp = q.x;
  Fp2 yp = q.y;
  Fp2 xn = fp2_add(fp2_mul(fp2_add(fp2_mul(fp2_add(fp2_mul(
    iso_x_num[3], xp), iso_x_num[2]), xp), iso_x_num[1]), xp), iso_x_num[0]);
  Fp2 xd = fp2_add(fp2_mul(fp2_add(xp, iso_x_den[1]), xp), iso_x_den[0]);
  Fp2 yn = fp2_add(fp2_mul(fp2_add(fp2_mul(fp2_add(fp2_mul(
    iso_y_num[3], xp), iso_y_num[2]), xp), iso_y_num[1]), xp), iso_y_num[0]);
  Fp2 yd = fp2_add(fp2_mul(fp2_add(fp2_mul(fp2_add(
    xp, iso_y_den[2]), xp), iso_y_den[1]), xp), iso_y_den[0]);
  Fp2Flag d;
  Fp2 inv_xd;
  Fp2 inv_yd;
  G2 out;
  if (fp2_is_zero(xd) || fp2_is_zero(yd)) return g2_identity();
  d = fp2_inv(fp2_mul(xd, yd));
  inv_xd = fp2_mul(d.value, yd);
  inv_yd = fp2_mul(d.value, xd);
  out.x = fp2_mul(xn, inv_xd);
  out.y = fp2_mul(fp2_mul(yp, yn), inv_yd);
  out.z = fp2_of(fp_one(), fp_zero());
  return out;
}

G2 bls12381_map_to_curve_g2(Fp2 u)
{
  G2 q = sswu_g2_iso(u);
  return iso_map_g2(q);
}

/* Endomorphism psi on Jacobian G2 (S8 Appendix G.3, Q-S10b-20 (a)). */
static G2 g2_psi(G2 p)
{
  G2 out;
  if (g2_is_identity(p)) return g2_identity();
  out.x = fp2_mul(g2_psi_c1, fp2_conj(p.x));
  out.y = fp2_mul(g2_psi_c2, fp2_conj(p.y));
  out.z = fp2_conj(p.z);
  return out;
}

static G2 g2_mul_chi(G2 p)
{
  return g2_neg(g2_mul(p, bls12381_chi_abs, CHI_BYTES));
}

/* Budroni-Pintore fast G2 cofactor clearing (S8 Appendix G.3, Q-S10b-20 (a)). */
G2 bls12381_clear_cofactor_g2(G2 p)
{
  G2 t1;
  G2 t2;
  G2 t3;
  if (g2_is_identity(p)) return g2_identity();
  t1 = g2_mul_chi(p);
  t2 = g2_psi(p);
  t3 = g2_psi(g2_psi(g2_dbl(p)));
  t3 = g2_add(t3, g2_neg(t2));
  t2 = g2_add(t1, t2);
  t2 = g2_mul_chi(t2);
  t3 = g2_add(t3, t2);
  t3 = g2_add(t3, g2_neg(t1));
  return g2_add(t3, g2_neg(p));
}

/* BLS12381G2_XMD:SHA-256_SSWU_RO_ (S8 sections 3 and 8.8.2). */
G2Flag bls12381_hash_to_curve_g2(const unsigned char *msg, size_t msg_len,
                                 const unsigned char *dst, size_t dst_len)
{
  Fp2 u[2];
  G2 q0;
  G2 q1;
  G2Flag out;
  if (!bls12381_hash_to_field_g2(msg, msg_len, dst, dst_len, u)) {
    out.value = g2_identity();
    out.ok = 0;
    return out;
  }
  q0 = bls12381_map_to_curve_g2(u[0]);
  q1 = bls12381_map_to_curve_g2(u[1]);
  out.value = bls12381_clear_cofactor_g2(g2_add(q0, q1));
  out.ok = 1;
  return out;
}

/* BLS_SIG_BLS12381G2_XMD:SHA-256_SSWU_RO_POP_ (S9 4.2.3, 43 ASCII bytes). */
const unsigned char bls12381_sig_pop_dst[BLS12381_SIG_POP_DST_LEN] = {
  0x42, 0x4c, 0x53, 0x5f, 0x53, 0x49, 0x47, 0x5f, 0x42, 0x4c, 0x53, 0x31,
  0x32, 0x33, 0x38, 0x31, 0x47, 0x32, 0x5f, 0x58, 0x4d, 0x44, 0x3a, 0x53,
  0x48, 0x41, 0x2d, 0x32, 0x35, 0x36, 0x5f, 0x53, 0x53, 0x57, 0x55, 0x5f,
  0x52, 0x4f, 0x5f, 0x50, 0x4f, 0x50, 0x5f
};

/* KeyValidate helper (S9 2.5): returns decoded G1 point with ok = 1 iff
   pk is a valid compressed non-identity point in subgroup G1. */
static G1Flag key_validate_point(const unsigned char pk[G1_BYTES])
{
  G1Flag fail;
  G1Flag xp;
  fail.value = g1_identity();
  fail.ok = 0;
  if (pk == NULL) return fail;
  xp = g1_from_bytes(pk);
  if (!xp.ok) return fail;
  if (g1_is_identity(xp.value)) return fail;
  if (!g1_in_subgroup(xp.value)) return fail;
  return xp;
}

int bls12381_key_validate(const unsigned char pk[G1_BYTES])
{
  return key_validate_point(pk).ok;
}

/* CoreVerify (S9 2.7, minimal-pubkey-size S9 2.2) with shared final_exp
   (Q-S10b-17 (a)): e(xP, Q) == e(G1, R) iff final_exp(M(xP, Q) * M(-G1, R)) == 1. */
int bls12381_core_verify(const unsigned char pk[G1_BYTES],
                         const unsigned char *msg, size_t msg_len,
                         const unsigned char sig[G2_BYTES],
                         const unsigned char *dst, size_t dst_len)
{
  G2Flag r;
  G1Flag xp;
  G2Flag q;
  Fp12 m1;
  Fp12 m2;
  Fp12 c;
  if (pk == NULL || sig == NULL) return 0;
  if (msg == NULL && msg_len > 0u) return 0;
  if (dst == NULL && dst_len > 0u) return 0;
  r = g2_decode(sig);
  if (!r.ok) return 0;
  xp = key_validate_point(pk);
  if (!xp.ok) return 0;
  q = bls12381_hash_to_curve_g2(msg, msg_len, dst, dst_len);
  if (!q.ok) return 0;
  m1 = bls12381_miller_loop(xp.value, q.value);
  m2 = bls12381_miller_loop(g1_neg(g1_generator()), r.value);
  c = bls12381_final_exp(fp12_mul(m1, m2));
  return fp12_eq(c, fp12_one());
}

int bls12381_verify(const unsigned char pk[G1_BYTES],
                    const unsigned char *msg, size_t msg_len,
                    const unsigned char sig[G2_BYTES])
{
  return bls12381_core_verify(pk, msg, msg_len, sig,
                              bls12381_sig_pop_dst,
                              BLS12381_SIG_POP_DST_LEN);
}
