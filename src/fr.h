/* Field arithmetic for the circuit witness path (S17 u3c).
   Fixed-size 8 x uint32_t limbs, low limb first, zero heap allocation.
   Supports BN254 scalar field r and BabyBear prime field p. */
#ifndef LANG_FR_H
#define LANG_FR_H

#include <stddef.h>
#include <stdint.h>

enum { FR_LIMBS = 8 };

typedef enum {
  FR_BN254 = 0,
  FR_BABYBEAR = 1
} FrField;

/* Canonical element in [0, mod - 1], 8 limbs of 32 bits, low limb first.
   For FR_BABYBEAR, limbs 1 to 7 are 0. */
typedef struct {
  uint32_t limb[FR_LIMBS];
} Fr;

/* Field moduli, low limb first. */
extern const uint32_t FR_BN254_R[FR_LIMBS];
extern const uint32_t FR_BABYBEAR_P[FR_LIMBS];

/* Returns 0. */
Fr fr_zero(void);

/* Converts V modulo FIELD to a canonical element. */
Fr fr_from_u64(FrField field, uint64_t v);

/* Copies COUNT (1 to 8) low-limb-first words into OUT (zero-extending upper
   limbs). Returns 1 if COUNT is in 1 to 8 and the value is below the modulus
   of FIELD, else returns 0 and sets OUT to 0. */
int fr_from_limbs(FrField field, const uint32_t *limbs, size_t count, Fr *out);

/* Compares A and B as unsigned 256-bit integers: -1, 0 or 1. */
int fr_cmp(Fr a, Fr b);

/* Returns 1 when A is 0, else 0. */
int fr_is_zero(Fr a);

/* Returns 1 when A is below the modulus of FIELD, else 0. */
int fr_below(FrField field, Fr a);

/* Returns (A + B) mod FIELD for canonical A and B. */
Fr fr_add(FrField field, Fr a, Fr b);

/* Returns (A - B) mod FIELD for canonical A and B. */
Fr fr_sub(FrField field, Fr a, Fr b);

/* Returns (A * B) mod FIELD for canonical A and B. */
Fr fr_mul(FrField field, Fr a, Fr b);

/* Returns A^(mod - 2) mod FIELD for canonical A, or 0 when A is 0. */
Fr fr_inv(FrField field, Fr a);

#endif
