/* Field arithmetic for the circuit witness path (S17 u3c).
   All operations are C99 and use zero heap allocation. */
#include "fr.h"

/* BN254 scalar field modulus r (matches src/halo2.c and src/circuit.c). */
const uint32_t FR_BN254_R[FR_LIMBS] = {
  0xf0000001u, 0x43e1f593u, 0x79b97091u, 0x2833e848u,
  0x8181585du, 0xb85045b6u, 0xe131a029u, 0x30644e72u
};

/* BabyBear prime modulus p = 2013265921 (15 * 2^27 + 1). */
const uint32_t FR_BABYBEAR_P[FR_LIMBS] = {
  2013265921u, 0u, 0u, 0u, 0u, 0u, 0u, 0u
};

static const uint32_t *fr_mod_limbs(FrField field) {
  switch (field) {
    case FR_BN254:
      return FR_BN254_R;
    case FR_BABYBEAR:
      return FR_BABYBEAR_P;
  }
  return FR_BN254_R;
}

static int fr_below_limbs(const uint32_t a[FR_LIMBS], const uint32_t m[FR_LIMBS]) {
  int i;
  for (i = FR_LIMBS - 1; i >= 0; i--) {
    if (a[i] != m[i])
      return a[i] < m[i];
  }
  return 0;
}

/* Adds M into A mod 2^256. */
static void fr_add_raw(uint32_t a[FR_LIMBS], const uint32_t m[FR_LIMBS]) {
  uint64_t carry = 0u;
  int i;
  for (i = 0; i < FR_LIMBS; i++) {
    uint64_t s = (uint64_t)a[i] + (uint64_t)m[i] + carry;
    a[i] = (uint32_t)s;
    carry = s >> 32u;
  }
}

/* Subtracts M from A mod 2^256. */
static void fr_sub_raw(uint32_t a[FR_LIMBS], const uint32_t m[FR_LIMBS]) {
  uint64_t borrow = 0u;
  int i;
  for (i = 0; i < FR_LIMBS; i++) {
    uint64_t av = (uint64_t)a[i];
    uint64_t mv = (uint64_t)m[i] + borrow;
    if (av >= mv) {
      a[i] = (uint32_t)(av - mv);
      borrow = 0u;
    } else {
      a[i] = (uint32_t)(((uint64_t)1u << 32u) + av - mv);
      borrow = 1u;
    }
  }
}

/* Exact reduction of a 16-limb product (low limb first) mod BN254_R.
   Because 2 * BN254_R < 2^255 < 2^256, doubling a canonical remainder
   never overflows 8 limbs. */
static Fr fr_reduce_bn254(const uint32_t prod[16]) {
  Fr rem = fr_zero();
  int top = 15;
  int i;
  int b;
  while (top >= 0 && prod[top] == 0u)
    top--;
  for (i = top; i >= 0; i--) {
    uint32_t word = prod[i];
    for (b = 31; b >= 0; b--) {
      uint32_t carry = (word >> (unsigned)b) & 1u;
      int k;
      for (k = 0; k < FR_LIMBS; k++) {
        uint32_t next = rem.limb[k] >> 31u;
        rem.limb[k] = (rem.limb[k] << 1u) | carry;
        carry = next;
      }
      if (!fr_below_limbs(rem.limb, FR_BN254_R))
        fr_sub_raw(rem.limb, FR_BN254_R);
    }
  }
  return rem;
}

static Fr fr_mul_bn254(Fr a, Fr b) {
  uint32_t prod[16];
  int i;
  int j;
  for (i = 0; i < 16; i++)
    prod[i] = 0u;
  for (i = 0; i < FR_LIMBS; i++) {
    uint64_t carry = 0u;
    for (j = 0; j < FR_LIMBS; j++) {
      uint64_t t = (uint64_t)prod[i + j] +
                   (uint64_t)a.limb[i] * (uint64_t)b.limb[j] + carry;
      prod[i + j] = (uint32_t)t;
      carry = t >> 32u;
    }
    prod[i + FR_LIMBS] = (uint32_t)carry;
  }
  return fr_reduce_bn254(prod);
}

Fr fr_zero(void) {
  Fr out;
  int i;
  for (i = 0; i < FR_LIMBS; i++)
    out.limb[i] = 0u;
  return out;
}

Fr fr_from_u64(FrField field, uint64_t v) {
  Fr out = fr_zero();
  switch (field) {
    case FR_BN254:
      out.limb[0] = (uint32_t)(v & 0xffffffffu);
      out.limb[1] = (uint32_t)(v >> 32u);
      return out;
    case FR_BABYBEAR:
      out.limb[0] = (uint32_t)(v % (uint64_t)FR_BABYBEAR_P[0]);
      return out;
  }
  return out;
}

int fr_from_limbs(FrField field, const uint32_t *limbs, size_t count, Fr *out) {
  Fr tmp = fr_zero();
  size_t i;
  if (out != NULL)
    *out = tmp;
  if (limbs == NULL || out == NULL || count == 0u || count > (size_t)FR_LIMBS)
    return 0;
  for (i = 0u; i < count; i++)
    tmp.limb[i] = limbs[i];
  if (!fr_below(field, tmp))
    return 0;
  *out = tmp;
  return 1;
}

int fr_cmp(Fr a, Fr b) {
  int i;
  for (i = FR_LIMBS - 1; i >= 0; i--) {
    if (a.limb[i] < b.limb[i])
      return -1;
    if (a.limb[i] > b.limb[i])
      return 1;
  }
  return 0;
}

int fr_is_zero(Fr a) {
  uint32_t acc = 0u;
  int i;
  for (i = 0; i < FR_LIMBS; i++)
    acc |= a.limb[i];
  return acc == 0u;
}

int fr_below(FrField field, Fr a) {
  return fr_below_limbs(a.limb, fr_mod_limbs(field));
}

Fr fr_add(FrField field, Fr a, Fr b) {
  Fr out = fr_zero();
  switch (field) {
    case FR_BABYBEAR: {
      uint64_t sum = (uint64_t)a.limb[0] + (uint64_t)b.limb[0];
      if (sum >= (uint64_t)FR_BABYBEAR_P[0])
        sum -= (uint64_t)FR_BABYBEAR_P[0];
      out.limb[0] = (uint32_t)sum;
      return out;
    }
    case FR_BN254: {
      uint64_t carry = 0u;
      int i;
      for (i = 0; i < FR_LIMBS; i++) {
        uint64_t s = (uint64_t)a.limb[i] + (uint64_t)b.limb[i] + carry;
        out.limb[i] = (uint32_t)s;
        carry = s >> 32u;
      }
      if (carry != 0u || !fr_below_limbs(out.limb, FR_BN254_R))
        fr_sub_raw(out.limb, FR_BN254_R);
      return out;
    }
  }
  return out;
}

Fr fr_sub(FrField field, Fr a, Fr b) {
  Fr out = fr_zero();
  switch (field) {
    case FR_BABYBEAR: {
      uint32_t av = a.limb[0];
      uint32_t bv = b.limb[0];
      uint32_t p = FR_BABYBEAR_P[0];
      if (av >= bv)
        out.limb[0] = av - bv;
      else
        out.limb[0] = (uint32_t)((uint64_t)av + (uint64_t)p - (uint64_t)bv);
      return out;
    }
    case FR_BN254: {
      uint64_t borrow = 0u;
      int i;
      for (i = 0; i < FR_LIMBS; i++) {
        uint64_t av = (uint64_t)a.limb[i];
        uint64_t bv = (uint64_t)b.limb[i] + borrow;
        if (av >= bv) {
          out.limb[i] = (uint32_t)(av - bv);
          borrow = 0u;
        } else {
          out.limb[i] = (uint32_t)(((uint64_t)1u << 32u) + av - bv);
          borrow = 1u;
        }
      }
      if (borrow != 0u)
        fr_add_raw(out.limb, FR_BN254_R);
      return out;
    }
  }
  return out;
}

Fr fr_mul(FrField field, Fr a, Fr b) {
  switch (field) {
    case FR_BABYBEAR: {
      Fr out = fr_zero();
      uint64_t prod = (uint64_t)a.limb[0] * (uint64_t)b.limb[0];
      out.limb[0] = (uint32_t)(prod % (uint64_t)FR_BABYBEAR_P[0]);
      return out;
    }
    case FR_BN254:
      return fr_mul_bn254(a, b);
  }
  return fr_zero();
}

Fr fr_inv(FrField field, Fr a) {
  if (fr_is_zero(a))
    return fr_zero();
  switch (field) {
    case FR_BABYBEAR: {
      uint32_t exp = FR_BABYBEAR_P[0] - 2u;
      Fr res = fr_from_u64(FR_BABYBEAR, 1u);
      Fr base = a;
      while (exp != 0u) {
        if ((exp & 1u) != 0u)
          res = fr_mul(FR_BABYBEAR, res, base);
        base = fr_mul(FR_BABYBEAR, base, base);
        exp >>= 1u;
      }
      return res;
    }
    case FR_BN254: {
      uint32_t exp[FR_LIMBS];
      Fr res = fr_from_u64(FR_BN254, 1u);
      int started = 0;
      int i;
      int b;
      for (i = 0; i < FR_LIMBS; i++)
        exp[i] = FR_BN254_R[i];
      /* FR_BN254_R[0] is 0xf0000001u, so subtracting 2 does not borrow. */
      exp[0] -= 2u;
      for (i = FR_LIMBS - 1; i >= 0; i--) {
        for (b = 31; b >= 0; b--) {
          uint32_t bit = (exp[i] >> (unsigned)b) & 1u;
          if (!started) {
            if (bit == 0u)
              continue;
            res = a;
            started = 1;
          } else {
            res = fr_mul_bn254(res, res);
            if (bit != 0u)
              res = fr_mul_bn254(res, a);
          }
        }
      }
      return res;
    }
  }
  return fr_zero();
}
