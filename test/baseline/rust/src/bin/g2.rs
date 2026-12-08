//! G2: a UTxO spend (g2-utxo.lang).
//!
//! Mint makes an output with value 5, and Spend moves the value of an output
//! to a different key. A second spend of the same output gives None.
use std::collections::BTreeMap;
use std::iter::once;

#[derive(Clone, Copy, Eq, Ord, PartialEq, PartialOrd)]
struct UtxoKey(u64);

#[derive(Clone, Copy)]
struct Amount(u64);

#[derive(Clone, Copy)]
enum Tx {
    Mint { key: UtxoKey, val: Amount },
    Spend { src: UtxoKey, dst: UtxoKey },
}

/// Return None when n is 0, else Some(n).
fn chk(n: Amount) -> Option<Amount> {
    if n.0 == 0 {
        None
    } else {
        Some(n)
    }
}

/// Return a copy of state with key mapped to val.
fn put_utxo(
    state: &BTreeMap<UtxoKey, Amount>,
    key: UtxoKey,
    val: Amount,
) -> BTreeMap<UtxoKey, Amount> {
    state
        .iter()
        .map(|(&k, &v)| (k, v))
        .chain(once((key, val)))
        .collect()
}

/// Run one Mint or Spend transaction on the UTxO state.
fn step(state: &BTreeMap<UtxoKey, Amount>, tx: Tx) -> Option<BTreeMap<UtxoKey, Amount>> {
    match tx {
        Tx::Mint { key, val } => Some(put_utxo(state, key, val)),
        Tx::Spend { src, dst } => {
            let v = state.get(&src).map_or(Amount(0), |&a| a);
            chk(v).map(|c| {
                let cleared = put_utxo(state, src, Amount(0));
                put_utxo(&cleared, dst, c)
            })
        }
    }
}

/// Run trace from the zero state and read Utxo(key).
fn value_at(key: UtxoKey, trace: &[Tx]) -> Option<Amount> {
    let result = trace
        .iter()
        .try_fold(BTreeMap::new(), |state, &tx| step(&state, tx));
    result.map(|state| state.get(&key).map_or(Amount(0), |&a| a))
}

/// Format a kit Maybe Nat result as decimal Nat or none.
fn show_maybe_nat(value: Option<Amount>) -> String {
    value.map_or_else(|| "none".to_string(), |n| n.0.to_string())
}

fn main() {
    let t_spend = [
        Tx::Mint {
            key: UtxoKey(0),
            val: Amount(5),
        },
        Tx::Spend {
            src: UtxoKey(0),
            dst: UtxoKey(1),
        },
    ];
    let t_twice = [
        t_spend.as_slice(),
        &[Tx::Spend {
            src: UtxoKey(0),
            dst: UtxoKey(2),
        }],
    ]
    .concat();
    println!("{}", show_maybe_nat(value_at(UtxoKey(1), &t_spend)));
    println!("{}", show_maybe_nat(value_at(UtxoKey(0), &t_spend)));
    println!("{}", show_maybe_nat(value_at(UtxoKey(2), &t_twice)));
}
