/* quotient-lang S10b u2b (Q-S10b-1 (a)): the BLS12-381 field of the node,
 * own C99 code (PLAN S10b). Fp is the base field. Fp2 = Fp[u] / (u^2 + 1).
 * The node uses the field for the BLS checks of keyOk (Q-S10b-5 (a)). The
 * node does verify only (Q-S10b-4 (a)), so the code does not need
 * constant time.
 *
 * Sources of the constants:
 * S1 RFC 9380, https://www.rfc-editor.org/rfc/rfc9380.html, section
 *   8.8.1 (p) and section 8.8.2 (m: 2, Z: -(2 + I)).
 * S2 draft-irtf-cfrg-pairing-friendly-curves-16,
 *   https://datatracker.ietf.org/doc/html/draft-irtf-cfrg-pairing-friendly-curves,
 *   section 4.2.1 BLS12-381 (chi, p, r, b: 4, b': 4 * (u + 1), G1 x y, G2
 *   x'_0 x'_1 y'_0 y'_1).
 * S3 eprint 2012/685 Algorithm 9 (https://eprint.iacr.org/2012/685.pdf):
 *   the steps of fp2_sqrt (Q-S10b-10 (a)).
 * S4 Explicit-Formulas Database,
 *   https://hyperelliptic.org/EFD/g1p/auto-shortw-jacobian-0.html:
 *   dbl-2009-l and add-2007-bl (Q-S10b-14 (a)).
 * S5 the S2 draft, section 5.3 (the C, I and S bits), section 5.4 (the
 *   checks of a decode), Table 1 and Appendix D.1 (the bytes of G1 and
 *   G2).
 * S6 draft-irtf-cfrg-bls-signature-07,
 *   https://datatracker.ietf.org/doc/html/draft-irtf-cfrg-bls-signature,
 *   section 1.3, section 2.5 and Appendix A (the compressed form).
 * S7 the S2 draft, section 2.2, section 4.2.1 (chi, h, psi), Appendix A
 *   and A.2 (Line_function, the optimal ate pairing), Appendix B (B.1,
 *   B.2) and Appendix C (the BLS12-381 e_0 to e_11 values).
 * S8 RFC 9380, https://www.rfc-editor.org/rfc/rfc9380.txt, sections 3,
 *   4.1, 5.2, 5.3.1, 5.3.3, 6.6.2, 6.6.3, 7, 8.8.2 (h_eff, Z, A', B')
 *   and Appendices E.3 (3-isogeny map), G.3 (fast G2 cofactor clearing),
 *   J.10.1, K.1 and K.2 (BLS12381G2_XMD:SHA-256_SSWU_RO_ vectors).
 * S9 draft-irtf-cfrg-bls-signature-05,
 *   https://www.ietf.org/archive/id/draft-irtf-cfrg-bls-signature-05.txt,
 *   sections 2.2 (min-pk), 2.5 (KeyValidate), 2.7 (CoreVerify),
 *   3.3 (Proof of possession) and 4.2.3 (POP DST).
 * p: S1 8.8.1 and S2 4.2.1. b = 4: S2 4.2.1. The other constants (p',
 * R mod p, R^2 mod p, 4 R mod p and the 4 exponents) come from p. A
 * python3 script made them and checked each one with an identity before
 * it wrote them (Q-S10b-11 (a)). */
#ifndef QUOTIENT_NODE_BLS12381_H
#define QUOTIENT_NODE_BLS12381_H
#include <stddef.h>
#include <stdint.h>

enum { FP_LIMBS = 12, FP_BYTES = 48 };

/* An element of Fp in the Montgomery form a * R mod p, R = 2^384: 12 limbs
 * of 32 bits, the low limb first. Each function keeps the value less than
 * p, so fp_eq can compare the limbs. */
typedef struct {
  uint32_t v[FP_LIMBS];
} Fp;
/* An element c0 + c1 * u of Fp2, u^2 = -1. */
typedef struct {
  Fp c0;
  Fp c1;
} Fp2;
/* A value and its flag: ok is 1 when the value is correct, else 0. */
typedef struct {
  Fp value;
  int ok;
} FpFlag;
typedef struct {
  Fp2 value;
  int ok;
} Fp2Flag;
/* 48 bytes, big-endian. */
typedef struct {
  unsigned char b[FP_BYTES];
} FpBytes;

/* The limbs of p (the low limb first) and p' = -p^-1 mod 2^32 (the CIOS
 * factor). */
extern const uint32_t bls12381_p_limbs[FP_LIMBS];
extern const uint32_t bls12381_p_prime;
/* R^2 mod p as plain limbs: the product of a plain value and this value
 * gives the Montgomery form. */
extern const uint32_t bls12381_r2_limbs[FP_LIMBS];
/* b = 4 of the G1 curve in the Montgomery form (4 R mod p). */
extern const Fp bls12381_b;
/* 48-byte big-endian constants: p and the exponents of fp_inv (p - 2),
 * fp_sqrt ((p + 1) / 4) and fp2_sqrt ((p - 3) / 4 and (p - 1) / 2). */
extern const unsigned char bls12381_p[FP_BYTES];
extern const unsigned char bls12381_p_minus_2[FP_BYTES];
extern const unsigned char bls12381_p_plus_1_div_4[FP_BYTES];
extern const unsigned char bls12381_p_minus_3_div_4[FP_BYTES];
extern const unsigned char bls12381_p_minus_1_div_2[FP_BYTES];

/* Fp. */
Fp fp_zero(void);
Fp fp_one(void);
/* IN (48 bytes, big-endian) to the Montgomery form. ok is 0 when the
 * value is p or more; the value is then 0. */
FpFlag fp_from_bytes(const unsigned char in[FP_BYTES]);
/* The plain value of A, 48 bytes big-endian. */
FpBytes fp_to_bytes(Fp a);
Fp fp_add(Fp a, Fp b);
Fp fp_sub(Fp a, Fp b);
Fp fp_neg(Fp a);
/* The CIOS Montgomery product: a * b / R mod p. */
Fp fp_mul(Fp a, Fp b);
Fp fp_sqr(Fp a);
/* A^E. E is SIZE bytes, big-endian. A^0 = 1. */
Fp fp_pow(Fp a, const unsigned char *e, size_t size);
/* A^(p - 2). 0 gives 0 and ok 0. */
FpFlag fp_inv(Fp a);
/* A^((p + 1) / 4) (p = 3 mod 4). ok is 1 only when the square of the
 * value is A. */
FpFlag fp_sqrt(Fp a);
int fp_eq(Fp a, Fp b);
int fp_is_zero(Fp a);
/* RFC 9380 section 4.1 (m = 1): the parity of the plain value. */
int fp_sgn0(Fp a);

/* Fp2. */
Fp2 fp2_add(Fp2 a, Fp2 b);
Fp2 fp2_sub(Fp2 a, Fp2 b);
Fp2 fp2_neg(Fp2 a);
/* c0 - c1 * u. */
Fp2 fp2_conj(Fp2 a);
/* Karatsuba: 3 products in Fp. */
Fp2 fp2_mul(Fp2 a, Fp2 b);
Fp2 fp2_sqr(Fp2 a);
/* A * (1 + u), for the Fp6 and Fp12 tower (u3). */
Fp2 fp2_mul_nr(Fp2 a);
/* conj(A) / (c0^2 + c1^2). 0 gives 0 and ok 0. */
Fp2Flag fp2_inv(Fp2 a);
/* A^E. E is SIZE bytes, big-endian. A^0 = 1. */
Fp2 fp2_pow(Fp2 a, const unsigned char *e, size_t size);
/* eprint 2012/685 Algorithm 9 (p = 3 mod 4). ok is 1 only when the
 * square of the value is A. */
Fp2Flag fp2_sqrt(Fp2 a);
int fp2_eq(Fp2 a, Fp2 b);
int fp2_is_zero(Fp2 a);
/* RFC 9380 section 4.1 (m = 2). */
int fp2_sgn0(Fp2 a);

/* Fp6 = Fp2[v] / (v^3 - (1 + u)) (S2 4.2.1). An element
 * c0 + c1 v + c2 v^2. */
typedef struct {
  Fp2 c0;
  Fp2 c1;
  Fp2 c2;
} Fp6;
typedef struct {
  Fp6 value;
  int ok;
} Fp6Flag;
Fp6 fp6_zero(void);
Fp6 fp6_one(void);
Fp6 fp6_add(Fp6 a, Fp6 b);
Fp6 fp6_sub(Fp6 a, Fp6 b);
Fp6 fp6_neg(Fp6 a);
/* Karatsuba: 6 products in Fp2. */
Fp6 fp6_mul(Fp6 a, Fp6 b);
Fp6 fp6_sqr(Fp6 a);
/* A * v: c0 + c1 v + c2 v^2 gives (1 + u) c2 + c0 v + c1 v^2. */
Fp6 fp6_mul_v(Fp6 a);
/* The norm form. 0 gives 0 and ok 0. */
Fp6Flag fp6_inv(Fp6 a);
int fp6_eq(Fp6 a, Fp6 b);
int fp6_is_zero(Fp6 a);

/* Fp12 = Fp6[w] / (w^2 - v) (S2 4.2.1). An element c0 + c1 w. */
typedef struct {
  Fp6 c0;
  Fp6 c1;
} Fp12;
typedef struct {
  Fp12 value;
  int ok;
} Fp12Flag;
Fp12 fp12_zero(void);
Fp12 fp12_one(void);
Fp12 fp12_add(Fp12 a, Fp12 b);
Fp12 fp12_sub(Fp12 a, Fp12 b);
Fp12 fp12_neg(Fp12 a);
/* Karatsuba: 3 products in Fp6. */
Fp12 fp12_mul(Fp12 a, Fp12 b);
/* The complex form: 2 products in Fp6. */
Fp12 fp12_sqr(Fp12 a);
/* c0 - c1 w: the p^6 Frobenius map (u4). */
Fp12 fp12_conj(Fp12 a);
/* conj(A) / (c0^2 - v c1^2). 0 gives 0 and ok 0. */
Fp12Flag fp12_inv(Fp12 a);
/* A^E. E is SIZE bytes, big-endian. A^0 = 1. */
Fp12 fp12_pow(Fp12 a, const unsigned char *e, size_t size);
int fp12_eq(Fp12 a, Fp12 b);

/* G1 and G2 (u3c). G1: y^2 = x^3 + 4 over Fp; G2: y^2 = x^3 + 4 (1 + u)
   over Fp2 (S5). bls12381_r: the group order r, 32 bytes big-endian
   (S5). */
enum { R_BYTES = 32 };
extern const unsigned char bls12381_r[R_BYTES];

/* G1: Jacobian (X, Y, Z) over Fp, x = X / Z^2, y = Y / Z^3; Z = 0 is
   the identity (Q-S10b-14 (a), S4). */
typedef struct {
  Fp x;
  Fp y;
  Fp z;
} G1;
G1 g1_identity(void);
G1 g1_generator(void);
int g1_is_identity(G1 a);
G1 g1_neg(G1 a);
/* dbl-2009-l (S4). */
G1 g1_dbl(G1 a);
/* add-2007-bl (S4); an identity input and H = 0 first (K18). */
G1 g1_add(G1 a, G1 b);
/* Double and add over the big-endian scalar e of size bytes. */
G1 g1_mul(G1 a, const unsigned char *e, size_t size);
/* Cross products, no inverse. */
int g1_eq(G1 a, G1 b);
/* Z = 1, or the identity. */
G1 g1_to_affine(G1 a);
int g1_on_curve(G1 a);
/* [r] P = O (Q-S10b-13 (a)). */
int g1_in_subgroup(G1 a);

/* G2: Jacobian (X, Y, Z) over Fp2, x = X / Z^2, y = Y / Z^3; Z = 0 is
   the identity (Q-S10b-14 (a), S4). */
typedef struct {
  Fp2 x;
  Fp2 y;
  Fp2 z;
} G2;
G2 g2_identity(void);
G2 g2_generator(void);
int g2_is_identity(G2 a);
G2 g2_neg(G2 a);
/* dbl-2009-l (S4). */
G2 g2_dbl(G2 a);
/* add-2007-bl (S4); an identity input and H = 0 first (K18). */
G2 g2_add(G2 a, G2 b);
/* Double and add over the big-endian scalar e of size bytes. */
G2 g2_mul(G2 a, const unsigned char *e, size_t size);
/* Cross products, no inverse. */
int g2_eq(G2 a, G2 b);
/* Z = 1, or the identity. */
G2 g2_to_affine(G2 a);
int g2_on_curve(G2 a);
/* [r] P = O (Q-S10b-13 (a)). */
int g2_in_subgroup(G2 a);

/* Decode and encode (u3d): the compressed form (S5 5.3, S6 Appendix A).
   G1: 48 bytes, x. G2: 96 bytes, x1 first, then x0. Byte 0 holds the C
   bit (128), the I bit (64) and the S bit (32). from_bytes: the C bit
   must be 1. I bit 1: byte 0 must be 0xc0 and the other bytes 0; the
   value is O. Else each part of x must be less than p and x^3 + b must
   have a root; the S bit picks y (S5 5.3: the sign is 1 when y > (p - 1)
   / 2; in Fp2 the sign of y1, or of y0 when y1 = 0). ok is 0 for bad
   bytes; the value is then O. */
enum { G1_BYTES = 48, G2_BYTES = 96 };
typedef struct {
  G1 value;
  int ok;
} G1Flag;
typedef struct {
  unsigned char b[G1_BYTES];
} G1Bytes;
G1Flag g1_from_bytes(const unsigned char in[G1_BYTES]);
/* g1_from_bytes, then [r] P = O (S5 5.4); else ok 0 and O. */
G1Flag g1_decode(const unsigned char in[G1_BYTES]);
/* O gives 0xc0 and zeros. */
G1Bytes g1_to_bytes(G1 a);
typedef struct {
  G2 value;
  int ok;
} G2Flag;
typedef struct {
  unsigned char b[G2_BYTES];
} G2Bytes;
G2Flag g2_from_bytes(const unsigned char in[G2_BYTES]);
/* g2_from_bytes, then [r] P = O (S5 5.4); else ok 0 and O. */
G2Flag g2_decode(const unsigned char in[G2_BYTES]);
/* O gives 0xc0 and zeros. */
G2Bytes g2_to_bytes(G2 a);

/* Optimal ate pairing (u4; S7 Appendix A.2, Q-S10b-15 (a), Q-S10b-16 (a),
   Q-S10b-17 (a)). bls12381_chi_abs: |chi|, 8 bytes big-endian.
   bls12381_h: G1 cofactor (chi - 1)^2 / 3, 16 bytes big-endian. */
enum { CHI_BYTES = 8, H_BYTES = 16 };
extern const unsigned char bls12381_chi_abs[CHI_BYTES];
extern const unsigned char bls12381_h[H_BYTES];
/* a^p and a^(p^2) in Fp12. */
Fp12 fp12_frob1(Fp12 a);
Fp12 fp12_frob2(Fp12 a);
/* Optimal ate Miller loop on G1 and G2; O gives 1. */
Fp12 bls12381_miller_loop(G1 p, G2 q);
/* Exact final exponentiation f^((p^12 - 1) / r); 0 gives 0. */
Fp12 bls12381_final_exp(Fp12 f);
/* Optimal ate pairing e(p, q); O gives 1. */
Fp12 bls12381_pairing(G1 p, G2 q);

/* Hash-to-curve G2 (u5; S8, Q-S10b-19 (a), Q-S10b-20 (a), Q-S10b-21 (a)).
   bls12381_h_eff: the 636-bit G2 cofactor scalar (80 bytes big-endian,
   S8 8.8.2), exposed for blstool cross-checks against Appendix G.3. */
enum { H_EFF_BYTES = 80 };
extern const unsigned char bls12381_h_eff[H_EFF_BYTES];
/* expand_message_xmd with SHA-256 (S8 5.3.1, 5.3.3). Returns 1 on ok,
   0 when dst_len is 0, out_len > 8160, or a required pointer is NULL. */
int bls12381_expand_message_xmd(const unsigned char *msg, size_t msg_len,
                                const unsigned char *dst, size_t dst_len,
                                unsigned char *out, size_t out_len);
/* hash_to_field for BLS12-381 G2 (count = 2, m = 2, L = 64; S8 5.2). */
int bls12381_hash_to_field_g2(const unsigned char *msg, size_t msg_len,
                              const unsigned char *dst, size_t dst_len,
                              Fp2 out[2]);
/* Simplified SWU on E prime followed by the 3-isogeny map to E (S8 6.6.3,
   Appendix E.3). */
G2 bls12381_map_to_curve_g2(Fp2 u);
/* Fast G2 cofactor clearing (S8 Appendix G.3), equal to [h_eff] P. */
G2 bls12381_clear_cofactor_g2(G2 p);
/* BLS12381G2_XMD:SHA-256_SSWU_RO_ (S8 3, 8.8.2). ok is 0 if expand fails. */
G2Flag bls12381_hash_to_curve_g2(const unsigned char *msg, size_t msg_len,
                                 const unsigned char *dst, size_t dst_len);

/* BLS Verify for minimal-pubkey-size PoP (u6; S9 2.2, 2.5, 2.7, 4.2.3,
   Q-S10b-2 (a), Q-S10b-4 (a), Q-S10b-17 (a)). */
enum { BLS12381_SIG_POP_DST_LEN = 43 };
extern const unsigned char bls12381_sig_pop_dst[BLS12381_SIG_POP_DST_LEN];
/* KeyValidate (S9 2.5): valid compressed G1 point, not O, in subgroup G1. */
int bls12381_key_validate(const unsigned char pk[G1_BYTES]);
/* CoreVerify (S9 2.7) with explicit DST: checks sig decode/subgroup,
   KeyValidate(pk), hash_to_curve_g2(msg, dst) and e(pk, Q) == e(G1, sig)
   using one shared final_exp (Q-S10b-17 (a)). Returns 1 valid, 0 invalid. */
int bls12381_core_verify(const unsigned char pk[G1_BYTES],
                         const unsigned char *msg, size_t msg_len,
                         const unsigned char sig[G2_BYTES],
                         const unsigned char *dst, size_t dst_len);
/* Verify for BLS_SIG_BLS12381G2_XMD:SHA-256_SSWU_RO_POP_ (S9 3.3, 4.2.3). */
int bls12381_verify(const unsigned char pk[G1_BYTES],
                    const unsigned char *msg, size_t msg_len,
                    const unsigned char sig[G2_BYTES]);
#endif
