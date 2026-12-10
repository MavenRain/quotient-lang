/* Check tool for src/fr.c (S17 u3c).
   Checks BN254 and BabyBear field operations against independent Python
   integer vectors and ring identities. Prints `fr vectors: N checked` on
   stdout and exits 0 on pass; prints `FAIL fr ...` on stderr and exits 1
   on failure. */
#include <stdio.h>

#include "fr.h"

static int checked;
static int failed;

static void check(int ok, const char *name) {
  checked++;
  if (!ok) {
    failed++;
    fprintf(stderr, "FAIL fr %s\n", name);
  }
}

static Fr make_fr(const uint32_t limbs[FR_LIMBS]) {
  Fr out;
  int i;
  for (i = 0; i < FR_LIMBS; i++)
    out.limb[i] = limbs[i];
  return out;
}

static int eq_limbs(Fr got, const uint32_t want[FR_LIMBS]) {
  return fr_cmp(got, make_fr(want)) == 0;
}

static void check_bn254(void) {
  static const uint32_t r_minus_1_l[FR_LIMBS] = {
    0xf0000000u, 0x43e1f593u, 0x79b97091u, 0x2833e848u,
    0x8181585du, 0xb85045b6u, 0xe131a029u, 0x30644e72u
  };
  static const uint32_t r_minus_2_l[FR_LIMBS] = {
    0xefffffffu, 0x43e1f593u, 0x79b97091u, 0x2833e848u,
    0x8181585du, 0xb85045b6u, 0xe131a029u, 0x30644e72u
  };
  static const uint32_t r_plus_1_l[FR_LIMBS] = {
    0xf0000002u, 0x43e1f593u, 0x79b97091u, 0x2833e848u,
    0x8181585du, 0xb85045b6u, 0xe131a029u, 0x30644e72u
  };
  static const uint32_t two_p64_l[FR_LIMBS] = {
    0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u
  };
  static const uint32_t two_p128_l[FR_LIMBS] = {
    0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u
  };
  static const uint32_t two_p253_l[FR_LIMBS] = {
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0x20000000u
  };
  static const uint32_t two_p128_sq_l[FR_LIMBS] = {
    0x4ffffffbu, 0xac96341cu, 0x9f60cd29u, 0x36fc7695u,
    0x7879462eu, 0x666ea36fu, 0x9a07df2fu, 0x0e0a77c1u
  };
  static const uint32_t two_p253_sq_l[FR_LIMBS] = {
    0xe07885b7u, 0x4af32786u, 0x1719e160u, 0x79043fa7u,
    0x3fe57486u, 0xe2308148u, 0xa5f49ba2u, 0x12ef89e7u
  };
  static const uint32_t a1_l[FR_LIMBS] = {
    0xcddeeff0u, 0x899aabbcu, 0x45566778u, 0x01122334u,
    0xc6d7e8f9u, 0x8293a4b5u, 0x4e5f6071u, 0x2a1b2c3du
  };
  static const uint32_t b1_l[FR_LIMBS] = {
    0x87654321u, 0x0fedcba9u, 0x87654321u, 0x0fedcba9u,
    0x87654321u, 0x0fedcba9u, 0x87654321u, 0x1fedcba9u
  };
  static const uint32_t a1_plus_b1_l[FR_LIMBS] = {
    0x65443310u, 0x55a681d2u, 0x53023a08u, 0xe8cc0695u,
    0xccbbd3bcu, 0xda312aa8u, 0xf4930368u, 0x19a4a973u
  };
  static const uint32_t a1_minus_b1_l[FR_LIMBS] = {
    0x4679accfu, 0x79ace013u, 0xbdf12457u, 0xf124578au,
    0x3f72a5d7u, 0x72a5d90cu, 0xc6fa1d50u, 0x0a2d6093u
  };
  static const uint32_t b1_minus_a1_l[FR_LIMBS] = {
    0xa9865332u, 0xca351580u, 0xbbc84c39u, 0x370f90bdu,
    0x420eb285u, 0x45aa6caau, 0x1a3782d9u, 0x2636eddfu
  };
  static const uint32_t a1_mul_b1_l[FR_LIMBS] = {
    0xf99a9de9u, 0x59013b40u, 0xc686b374u, 0x809e47ebu,
    0x2187c72eu, 0x3933efb5u, 0x99e7664au, 0x2334b286u
  };
  static const uint32_t a2_l[FR_LIMBS] = {
    0x72167eecu, 0x32bfe49fu, 0x79b97091u, 0x2833e848u,
    0x8181585du, 0xb85045b6u, 0xe131a029u, 0x30644e72u
  };
  static const uint32_t b2_l[FR_LIMBS] = {
    0x0c48f350u, 0xbad16ddbu, 0x79b97090u, 0x2833e848u,
    0x8181585du, 0xb85045b6u, 0xe131a029u, 0x30644e72u
  };
  static const uint32_t a2_mul_b2_l[FR_LIMBS] = {
    0xe5823b85u, 0x4cfc186au, 0x3d546809u, 0x092c5649u,
    0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u
  };
  static const uint32_t a3_l[FR_LIMBS] = {
    0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu,
    0xffffffffu, 0xffffffffu, 0xffffffffu, 0x2fffffffu
  };
  static const uint32_t b3_l[FR_LIMBS] = {
    0xeeeeeeeeu, 0xeeeeeeeeu, 0xeeeeeeeeu, 0xeeeeeeeeu,
    0xeeeeeeeeu, 0xeeeeeeeeu, 0xeeeeeeeeu, 0x2eeeeeeeu
  };
  static const uint32_t a3_mul_b3_l[FR_LIMBS] = {
    0xebb3d0d9u, 0x076a5b84u, 0x6f8eee60u, 0xe52580a4u,
    0x9f71e1dbu, 0x46428124u, 0xbf99f476u, 0x07fed1cbu
  };
  static const uint32_t inv2_l[FR_LIMBS] = {
    0xf8000001u, 0xa1f0fac9u, 0x3cdcb848u, 0x9419f424u,
    0x40c0ac2eu, 0xdc2822dbu, 0x7098d014u, 0x18322739u
  };
  static const uint32_t inv3_l[FR_LIMBS] = {
    0xa0000001u, 0x2d414e62u, 0xfbd0f5b6u, 0x70229adau,
    0x0100e593u, 0xd03583cfu, 0x40cbc01bu, 0x2042def7u
  };
  static const uint32_t inv2p64_l[FR_LIMBS] = {
    0xe396ee4du, 0x2d3e8053u, 0xab3c92cdu, 0xca478dbeu,
    0x77f52a93u, 0xb2d8f06fu, 0xf7aa8f04u, 0x24d6ba07u
  };
  static const uint32_t inva1_l[FR_LIMBS] = {
    0xa7bd70a0u, 0x77389a92u, 0x6095969bu, 0x44272861u,
    0xcde62524u, 0x2f09023du, 0x761da90au, 0x1b7283e9u
  };
  static const uint32_t invb1_l[FR_LIMBS] = {
    0x68c13b37u, 0xd7ebc265u, 0x293cbf34u, 0x540b1158u,
    0xc6db2933u, 0xf08894eeu, 0x2f77abe5u, 0x1a6bbaeeu
  };

  Fr zero = fr_zero();
  Fr one = fr_from_u64(FR_BN254, 1u);
  Fr two = fr_from_u64(FR_BN254, 2u);
  Fr three = fr_from_u64(FR_BN254, 3u);
  Fr u64max = fr_from_u64(FR_BN254, 0xffffffffffffffffull);
  Fr rm1;
  Fr rm2;
  Fr two_p64;
  Fr two_p128;
  Fr two_p253;
  Fr a1;
  Fr b1;
  Fr a2;
  Fr b2;
  Fr a3;
  Fr b3;
  Fr tmp;
  Fr inv;

  check(fr_is_zero(zero) == 1, "bn254 zero is_zero");
  check(fr_is_zero(one) == 0, "bn254 one is_zero");
  check(fr_below(FR_BN254, zero) == 1, "bn254 below zero");
  check(fr_below(FR_BN254, u64max) == 1, "bn254 below u64max");
  check(u64max.limb[0] == 0xffffffffu && u64max.limb[1] == 0xffffffffu &&
        u64max.limb[2] == 0u && u64max.limb[7] == 0u,
        "bn254 from_u64 u64max");
  check(fr_below(FR_BN254, make_fr(r_minus_1_l)) == 1, "bn254 below r-1");
  check(fr_below(FR_BN254, make_fr(FR_BN254_R)) == 0, "bn254 below r");
  check(fr_below(FR_BN254, make_fr(r_plus_1_l)) == 0, "bn254 below r+1");

  check(fr_from_limbs(FR_BN254, r_minus_1_l, 8u, &rm1) == 1, "bn254 from_limbs r-1");
  check(fr_from_limbs(FR_BN254, r_minus_2_l, 8u, &rm2) == 1, "bn254 from_limbs r-2");
  check(fr_from_limbs(FR_BN254, FR_BN254_R, 8u, &tmp) == 0 && fr_is_zero(tmp),
        "bn254 from_limbs rejects r");
  check(fr_from_limbs(FR_BN254, r_minus_1_l, 0u, &tmp) == 0,
        "bn254 from_limbs rejects count 0");
  check(fr_from_limbs(FR_BN254, r_minus_1_l, 9u, &tmp) == 0,
        "bn254 from_limbs rejects count 9");
  check(fr_from_limbs(FR_BN254, two_p64_l, 3u, &two_p64) == 1, "bn254 from_limbs 2^64");
  check(fr_from_limbs(FR_BN254, two_p128_l, 8u, &two_p128) == 1, "bn254 from_limbs 2^128");
  check(fr_from_limbs(FR_BN254, two_p253_l, 8u, &two_p253) == 1, "bn254 from_limbs 2^253");
  check(fr_from_limbs(FR_BN254, a1_l, 8u, &a1) == 1, "bn254 from_limbs a1");
  check(fr_from_limbs(FR_BN254, b1_l, 8u, &b1) == 1, "bn254 from_limbs b1");
  check(fr_from_limbs(FR_BN254, a2_l, 8u, &a2) == 1, "bn254 from_limbs a2");
  check(fr_from_limbs(FR_BN254, b2_l, 8u, &b2) == 1, "bn254 from_limbs b2");
  check(fr_from_limbs(FR_BN254, a3_l, 8u, &a3) == 1, "bn254 from_limbs a3");
  check(fr_from_limbs(FR_BN254, b3_l, 8u, &b3) == 1, "bn254 from_limbs b3");

  check(fr_cmp(zero, zero) == 0, "bn254 cmp eq");
  check(fr_cmp(one, two) == -1, "bn254 cmp lt low");
  check(fr_cmp(two, one) == 1, "bn254 cmp gt low");
  check(fr_cmp(b1, a1) == -1, "bn254 cmp lt high");
  check(fr_cmp(rm1, rm2) == 1, "bn254 cmp gt r-1 r-2");

  check(fr_is_zero(fr_add(FR_BN254, rm1, one)), "bn254 add (r-1)+1==0");
  check(fr_cmp(fr_add(FR_BN254, rm1, rm1), rm2) == 0, "bn254 add (r-1)+(r-1)==r-2");
  check(eq_limbs(fr_add(FR_BN254, a1, b1), a1_plus_b1_l), "bn254 add a1+b1 wrap");
  check(fr_cmp(fr_add(FR_BN254, u64max, one), two_p64) == 0, "bn254 add u64max+1==2^64");

  check(fr_cmp(fr_sub(FR_BN254, zero, one), rm1) == 0, "bn254 sub 0-1==r-1");
  check(fr_cmp(fr_sub(FR_BN254, one, two), rm1) == 0, "bn254 sub 1-2==r-1");
  check(fr_cmp(fr_sub(FR_BN254, two_p64, one), u64max) == 0, "bn254 sub 2^64-1==u64max");
  check(eq_limbs(fr_sub(FR_BN254, a1, b1), a1_minus_b1_l), "bn254 sub a1-b1 borrow");
  check(eq_limbs(fr_sub(FR_BN254, b1, a1), b1_minus_a1_l), "bn254 sub b1-a1 wrap");

  check(fr_is_zero(fr_mul(FR_BN254, zero, a1)), "bn254 mul 0*a1==0");
  check(fr_cmp(fr_mul(FR_BN254, one, a1), a1) == 0, "bn254 mul 1*a1==a1");
  check(fr_cmp(fr_mul(FR_BN254, rm1, rm1), one) == 0, "bn254 mul (r-1)*(r-1)==1");
  check(fr_cmp(fr_mul(FR_BN254, rm1, two), rm2) == 0, "bn254 mul (r-1)*2==r-2");
  check(fr_cmp(fr_mul(FR_BN254, two_p64, two_p64), two_p128) == 0,
        "bn254 mul 2^64*2^64==2^128");
  check(eq_limbs(fr_mul(FR_BN254, two_p128, two_p128), two_p128_sq_l),
        "bn254 mul 2^128*2^128 mod r");
  check(eq_limbs(fr_mul(FR_BN254, two_p253, two_p253), two_p253_sq_l),
        "bn254 mul 2^253*2^253 mod r");
  check(eq_limbs(fr_mul(FR_BN254, a1, b1), a1_mul_b1_l), "bn254 mul a1*b1");
  check(eq_limbs(fr_mul(FR_BN254, a2, b2), a2_mul_b2_l), "bn254 mul a2*b2");
  check(eq_limbs(fr_mul(FR_BN254, a3, b3), a3_mul_b3_l), "bn254 mul a3*b3");

  check(fr_is_zero(fr_inv(FR_BN254, zero)), "bn254 inv 0==0");
  check(fr_cmp(fr_inv(FR_BN254, one), one) == 0, "bn254 inv 1==1");
  check(fr_cmp(fr_inv(FR_BN254, rm1), rm1) == 0, "bn254 inv (r-1)==r-1");

  inv = fr_inv(FR_BN254, two);
  check(eq_limbs(inv, inv2_l) && fr_cmp(fr_mul(FR_BN254, two, inv), one) == 0,
        "bn254 inv 2");
  inv = fr_inv(FR_BN254, three);
  check(eq_limbs(inv, inv3_l) && fr_cmp(fr_mul(FR_BN254, three, inv), one) == 0,
        "bn254 inv 3");
  inv = fr_inv(FR_BN254, two_p64);
  check(eq_limbs(inv, inv2p64_l) && fr_cmp(fr_mul(FR_BN254, two_p64, inv), one) == 0,
        "bn254 inv 2^64");
  inv = fr_inv(FR_BN254, a1);
  check(eq_limbs(inv, inva1_l) && fr_cmp(fr_mul(FR_BN254, a1, inv), one) == 0,
        "bn254 inv a1");
  inv = fr_inv(FR_BN254, b1);
  check(eq_limbs(inv, invb1_l) && fr_cmp(fr_mul(FR_BN254, b1, inv), one) == 0,
        "bn254 inv b1");
}

static void check_babybear(void) {
  static const uint32_t bad_hi_l[2] = {1u, 1u};
  static const uint32_t p_word[1] = {2013265921u};
  static const uint32_t pm1_word[1] = {2013265920u};

  Fr zero = fr_zero();
  Fr one = fr_from_u64(FR_BABYBEAR, 1u);
  Fr two = fr_from_u64(FR_BABYBEAR, 2u);
  Fr seven = fr_from_u64(FR_BABYBEAR, 7u);
  Fr pm1 = fr_from_u64(FR_BABYBEAR, 2013265920u);
  Fr pm2 = fr_from_u64(FR_BABYBEAR, 2013265919u);
  Fr p_mod = fr_from_u64(FR_BABYBEAR, 2013265921u);
  Fr p_plus7 = fr_from_u64(FR_BABYBEAR, 2013265928u);
  Fr u64max = fr_from_u64(FR_BABYBEAR, 0xffffffffffffffffull);
  Fr x = fr_from_u64(FR_BABYBEAR, 1234567890u);
  Fr y = fr_from_u64(FR_BABYBEAR, 1000000000u);
  Fr z = fr_from_u64(FR_BABYBEAR, 987654321u);
  Fr two_p29 = fr_from_u64(FR_BABYBEAR, 1u << 29u);
  Fr v123 = fr_from_u64(FR_BABYBEAR, 123456789u);
  Fr tmp;
  Fr inv;

  check(fr_is_zero(p_mod), "bb from_u64 p==0");
  check(fr_cmp(p_plus7, seven) == 0, "bb from_u64 p+7==7");
  check(u64max.limb[0] == 1172168162u && u64max.limb[1] == 0u,
        "bb from_u64 u64max");
  check(fr_below(FR_BABYBEAR, pm1) == 1, "bb below p-1");
  check(fr_from_limbs(FR_BABYBEAR, pm1_word, 1u, &tmp) == 1 && fr_cmp(tmp, pm1) == 0,
        "bb from_limbs p-1");
  check(fr_from_limbs(FR_BABYBEAR, p_word, 1u, &tmp) == 0 && fr_is_zero(tmp),
        "bb from_limbs rejects p");
  check(fr_from_limbs(FR_BABYBEAR, bad_hi_l, 2u, &tmp) == 0 && fr_is_zero(tmp),
        "bb from_limbs rejects upper limb");

  check(fr_is_zero(fr_add(FR_BABYBEAR, pm1, one)), "bb add (p-1)+1==0");
  check(fr_cmp(fr_add(FR_BABYBEAR, pm1, pm1), pm2) == 0, "bb add (p-1)+(p-1)==p-2");
  check(fr_add(FR_BABYBEAR, x, y).limb[0] == 221301969u, "bb add x+y wrap");

  check(fr_cmp(fr_sub(FR_BABYBEAR, zero, one), pm1) == 0, "bb sub 0-1==p-1");
  check(fr_sub(FR_BABYBEAR, fr_from_u64(FR_BABYBEAR, 5u),
               fr_from_u64(FR_BABYBEAR, 12u)).limb[0] == 2013265914u,
        "bb sub 5-12 wrap");
  check(fr_sub(FR_BABYBEAR, fr_from_u64(FR_BABYBEAR, 100u),
               fr_from_u64(FR_BABYBEAR, 42u)).limb[0] == 58u,
        "bb sub 100-42");

  check(fr_is_zero(fr_mul(FR_BABYBEAR, zero, x)), "bb mul 0*x==0");
  check(fr_cmp(fr_mul(FR_BABYBEAR, pm1, pm1), one) == 0, "bb mul (p-1)*(p-1)==1");
  check(fr_mul(FR_BABYBEAR, x, z).limb[0] == 65001160u, "bb mul x*z");
  check(fr_mul(FR_BABYBEAR, two_p29, two_p29).limb[0] == 930576248u,
        "bb mul 2^29*2^29");

  check(fr_is_zero(fr_inv(FR_BABYBEAR, zero)), "bb inv 0==0");
  check(fr_cmp(fr_inv(FR_BABYBEAR, one), one) == 0, "bb inv 1==1");
  check(fr_cmp(fr_inv(FR_BABYBEAR, pm1), pm1) == 0, "bb inv (p-1)==p-1");

  inv = fr_inv(FR_BABYBEAR, two);
  check(inv.limb[0] == 1006632961u && fr_cmp(fr_mul(FR_BABYBEAR, two, inv), one) == 0,
        "bb inv 2");
  inv = fr_inv(FR_BABYBEAR, seven);
  check(inv.limb[0] == 862828252u && fr_cmp(fr_mul(FR_BABYBEAR, seven, inv), one) == 0,
        "bb inv 7");
  inv = fr_inv(FR_BABYBEAR, v123);
  check(inv.limb[0] == 266041062u && fr_cmp(fr_mul(FR_BABYBEAR, v123, inv), one) == 0,
        "bb inv 123456789");
}

int main(void) {
  check_bn254();
  check_babybear();
  if (failed != 0)
    return 1;
  printf("fr vectors: %d checked\n", checked);
  return 0;
}
