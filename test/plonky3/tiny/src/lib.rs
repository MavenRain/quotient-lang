//! quotient-plonky3-tiny: the Plonky3 AIR of the quotient-lang step circuit `tiny`.
//!
//! build/plonky3print prints this crate from the words of the step circuit,
//! so do not edit it: print it again.
//!
//! The layout: one wide row. The columns are the inputs, the weights, then
//! one column for each instruction that is not eq. The public values are the
//! inputs, then the outputs. The constraints have no row selector, so each
//! row of the trace must hold the same values.

use p3_air::{Air, AirBuilderWithPublicValues, BaseAir};
use p3_baby_bear::BabyBear;
use p3_field::PrimeCharacteristicRing;
use p3_matrix::dense::RowMajorMatrix;
use p3_matrix::Matrix;

/// The count of the columns: 2 inputs, 2 weights, 7 instruction values.
pub const WIDTH: usize = 11;

/// The count of the value numbers.
pub const VAL_COUNT: usize = 11;

/// The count of the inputs. Public values 0 .. INPUT_COUNT hold the inputs.
pub const INPUT_COUNT: usize = 2;

/// The count of the public values: 2 inputs, then 2 outputs.
pub const PUBLIC_COUNT: usize = 4;

/// The count of the rows: a power of two, the least that `prove` accepts at
/// the test config.
pub const HEIGHT: usize = 1;

/// The column of weight 0.
pub const FIRST_WEIGHT: usize = 2;

/// The column of output 0.
pub const FIRST_OUTPUT: usize = 9;

/// The inputs, in input-number order.
pub const INPUTS: [u32; 2] = [
    3,
    5,
];

/// The weights, in weight-number order.
pub const WEIGHTS: [u32; 2] = [
    7,
    2,
];

/// The outputs, in output-number order.
pub const OUTPUTS: [u32; 2] = [
    27,
    10,
];

/// The public values: the inputs, then the outputs.
pub const PUBLIC: [u32; PUBLIC_COUNT] = [
    3,
    5,
    27,
    10,
];

/// One non-eq instruction of the circuit. Row r defines column
/// INPUT_COUNT + WEIGHTS.len() + r.
#[derive(Clone, Copy, Debug)]
pub enum Row {
    /// Column v = constant k.
    Const(u32),
    /// Column v = column a + column b.
    Add(usize, usize),
    /// Column v = column a - column b.
    Sub(usize, usize),
    /// Column v = column a * column b.
    Mul(usize, usize),
    /// Column v = column i, and public value INPUT_COUNT + o = column v.
    Out(usize, usize),
}

/// The non-eq instructions, in value-number order.
pub const PROGRAM: [Row; 7] = [
    Row::Const(11),
    Row::Mul(0, 2),
    Row::Add(5, 4),
    Row::Sub(6, 1),
    Row::Mul(1, 3),
    Row::Out(0, 7),
    Row::Out(1, 8),
];

/// The eq instructions: each constrains 2 columns to be equal.
pub const EQS: [(usize, usize); 2] = [
    (9, 7),
    (10, 8),
];

/// The AIR of `tiny`.
#[derive(Clone, Copy, Debug, Default)]
pub struct TinyAir;

impl<F> BaseAir<F> for TinyAir {
    fn width(&self) -> usize {
        WIDTH
    }
}

impl<AB: AirBuilderWithPublicValues> Air<AB> for TinyAir {
    fn eval(&self, builder: &mut AB) {
        let main = builder.main();
        let row = main.row_slice(0);
        let public = <[AB::PublicVar; PUBLIC_COUNT]>::try_from(builder.public_values()).ok();
        let valid = row
            .as_deref()
            .filter(|local| local.len() == WIDTH)
            .zip(public);
        // A row or a public value list of a different length fails here.
        builder.assert_zero(AB::Expr::from_bool(valid.is_none()));
        valid.into_iter().for_each(|(local, public)| {
            if VAL_COUNT == 0 {
                builder.assert_zero(local[0].clone());
            } else {
                (0..INPUT_COUNT).for_each(|i| {
                    builder.assert_eq(local[i].clone(), public[i]);
                });
                let base = INPUT_COUNT + WEIGHTS.len();
                PROGRAM.iter().enumerate().for_each(|(r, instr)| {
                    let v = base + r;
                    match *instr {
                        Row::Const(k) => {
                            builder.assert_eq(local[v].clone(), AB::Expr::from_u32(k));
                        }
                        Row::Add(a, b) => {
                            builder.assert_eq(local[v].clone(), local[a].clone() + local[b].clone());
                        }
                        Row::Sub(a, b) => {
                            builder.assert_eq(local[v].clone(), local[a].clone() - local[b].clone());
                        }
                        Row::Mul(a, b) => {
                            builder.assert_eq(local[v].clone(), local[a].clone() * local[b].clone());
                        }
                        Row::Out(o, i) => {
                            builder.assert_eq(local[v].clone(), local[i].clone());
                            builder.assert_eq(local[v].clone(), public[INPUT_COUNT + o]);
                        }
                    }
                });
                EQS.iter().for_each(|&(i, j)| {
                    builder.assert_eq(local[i].clone(), local[j].clone());
                });
            }
        });
    }
}

/// The values as BabyBear elements.
pub fn field<const N: usize>(values: [u32; N]) -> [BabyBear; N] {
    values.map(BabyBear::new)
}

/// Evaluate PROGRAM to produce row 0 of the trace.
pub fn row(inputs: &[BabyBear], weights: &[BabyBear]) -> Vec<BabyBear> {
    let mut values = Vec::with_capacity(WIDTH);
    values.extend_from_slice(inputs);
    values.extend_from_slice(weights);
    PROGRAM.iter().for_each(|instr| {
        let next = match *instr {
            Row::Const(k) => BabyBear::new(k),
            Row::Add(a, b) => values[a] + values[b],
            Row::Sub(a, b) => values[a] - values[b],
            Row::Mul(a, b) => values[a] * values[b],
            Row::Out(_, i) => values[i],
        };
        values.push(next);
    });
    if values.is_empty() {
        values.push(BabyBear::ZERO);
    }
    values
}

/// The trace: `first` is row 0, then HEIGHT - 1 copies of the witness row.
pub fn trace(first: &[BabyBear]) -> RowMajorMatrix<BabyBear> {
    let witness = row(&field(INPUTS), &field(WEIGHTS));
    RowMajorMatrix::new(
        first
            .iter()
            .copied()
            .chain(core::iter::repeat_n(witness, HEIGHT - 1).flatten())
            .collect(),
        WIDTH,
    )
}

#[cfg(test)]
mod tests {
    use super::{field, row, trace, TinyAir, FIRST_OUTPUT, FIRST_WEIGHT, INPUTS, PUBLIC, WEIGHTS};
    use p3_baby_bear::{BabyBear, Poseidon2BabyBear};
    use p3_challenger::DuplexChallenger;
    use p3_commit::ExtensionMmcs;
    use p3_dft::Radix2DitParallel;
    use p3_field::extension::BinomialExtensionField;
    use p3_field::{Field, PrimeCharacteristicRing};
    use p3_fri::{create_test_fri_params, TwoAdicFriPcs};
    use p3_merkle_tree::MerkleTreeMmcs;
    use p3_symmetric::{PaddingFreeSponge, TruncatedPermutation};
    use p3_uni_stark::{prove, verify, StarkConfig};
    use rand::rngs::SmallRng;
    use rand::SeedableRng;

    // The BabyBear config of uni-stark/tests/fib_air.rs at the rev (test
    // values, not a secure config).
    type Val = BabyBear;
    type Perm = Poseidon2BabyBear<16>;
    type MyHash = PaddingFreeSponge<Perm, 16, 8, 8>;
    type MyCompress = TruncatedPermutation<Perm, 2, 8, 16>;
    type ValMmcs =
        MerkleTreeMmcs<<Val as Field>::Packing, <Val as Field>::Packing, MyHash, MyCompress, 8>;
    type Challenge = BinomialExtensionField<Val, 4>;
    type ChallengeMmcs = ExtensionMmcs<Val, Challenge, ValMmcs>;
    type Challenger = DuplexChallenger<Val, Perm, 16, 8>;
    type Dft = Radix2DitParallel<Val>;
    type Pcs = TwoAdicFriPcs<Val, Dft, ValMmcs, ChallengeMmcs>;
    type MyConfig = StarkConfig<Pcs, Challenge, Challenger>;

    fn config() -> MyConfig {
        let mut rng = SmallRng::seed_from_u64(1);
        let perm = Perm::new_from_rng_128(&mut rng);
        let hash = MyHash::new(perm.clone());
        let compress = MyCompress::new(perm.clone());
        let val_mmcs = ValMmcs::new(hash, compress);
        let challenge_mmcs = ChallengeMmcs::new(val_mmcs.clone());
        let fri_params = create_test_fri_params(challenge_mmcs, 0);
        let pcs = Pcs::new(Dft::default(), val_mmcs, fri_params);
        MyConfig::new(pcs, Challenger::new(perm))
    }

    /// Prove the trace with `first` as row 0, then verify the proof. In the
    /// dev profile, `prove` runs the debug check first: a failed constraint
    /// panics there.
    fn prove_and_verify(first: &[BabyBear]) -> Result<(), String> {
        let config = config();
        let public = field(PUBLIC);
        let proof = prove(&config, &TinyAir, trace(first), &public);
        verify(&config, &TinyAir, &proof, &public).map_err(|e| format!("verify: {e:?}"))
    }

    /// The witness row with the entry in `column` plus one.
    fn bump(column: usize) -> Vec<BabyBear> {
        row(&field(INPUTS), &field(WEIGHTS))
            .into_iter()
            .enumerate()
            .map(|(i, v)| if i == column { v + BabyBear::ONE } else { v })
            .collect()
    }

    #[test]
    fn accepts_witness() -> Result<(), String> {
        prove_and_verify(&row(&field(INPUTS), &field(WEIGHTS)))
    }

    #[test]
    #[should_panic(expected = "values didn't match on row 0")]
    fn rejects_mutated_output() {
        prove_and_verify(&bump(FIRST_OUTPUT)).unwrap_or_default();
    }

    #[test]
    #[should_panic(expected = "values didn't match on row 0")]
    fn rejects_mutated_weight() {
        prove_and_verify(&bump(FIRST_WEIGHT)).unwrap_or_default();
    }
}
