//! G5: a rollup of two Valid claims (g5-rollup.lang).
//!
//! A claim holds the start and end Merkle roots of a trace between two stores.
//! compose joins two claims when the end root of the first claim equals the
//! start root of the second claim. The families have no step, so each trace
//! keeps the store unchanged.
use std::collections::BTreeMap;
use std::iter::once;

#[derive(Clone, Copy, Eq, Ord, PartialEq, PartialOrd)]
struct UtxoKey(u64);

#[derive(Clone, Copy, Eq, PartialEq)]
struct Val(u64);

#[derive(Clone, Copy, Eq, PartialEq)]
struct Digest(u64);

#[derive(Clone, Copy)]
enum Tx {
    Spend { src: UtxoKey, dst: UtxoKey },
    Mint { key: UtxoKey, val: Val },
}

#[derive(Clone, Copy)]
struct Claim {
    start: Digest,
    end: Digest,
}

type Store = BTreeMap<UtxoKey, Val>;

const EMPTY_DIGEST: Digest = Digest(0);

/// Add two u64 values, returning x on overflow (kit natAdd fallback).
fn digest_add(x: u64, y: u64) -> u64 {
    if y <= u64::MAX - x {
        x + y
    } else {
        x
    }
}

/// Hash one key-value entry into a leaf digest.
fn store_leaf(_key: UtxoKey, val: Val) -> Digest {
    Digest(digest_add(val.0, 1))
}

/// Combine a leaf digest a with the right subtree digest b.
fn node_digest(a: Digest, b: Digest) -> Digest {
    let triple = digest_add(a.0, digest_add(a.0, a.0));
    Digest(digest_add(triple, digest_add(b.0, 1)))
}

/// Return an empty key-value store.
fn fm_empty() -> Store {
    BTreeMap::new()
}

/// Return a copy of store with key mapped to val.
fn fm_put(key: UtxoKey, val: Val, store: &Store) -> Store {
    store
        .iter()
        .map(|(&k, &v)| (k, v))
        .chain(once((key, val)))
        .collect()
}

/// Fold canonical ascending entries from right into the Merkle root.
fn store_root(store: &Store) -> Digest {
    store.iter().rev().fold(EMPTY_DIGEST, |acc, (&k, &v)| {
        node_digest(store_leaf(k, v), acc)
    })
}

/// Run a trace whose families have no step: keep the store unchanged.
fn eval_trace(trace: &[Tx], store: &Store) -> Store {
    trace.iter().fold(store.clone(), |state, &tx| match tx {
        Tx::Spend { src, dst } => {
            let _ = (src, dst);
            state
        }
        Tx::Mint { key, val } => {
            let _ = (key, val);
            state
        }
    })
}

/// Build a Valid claim when running trace on before gives after.
fn valid(before: &Store, trace: &[Tx], after: &Store) -> Option<Claim> {
    if eval_trace(trace, before) == *after {
        Some(Claim {
            start: store_root(before),
            end: store_root(after),
        })
    } else {
        None
    }
}

/// Join two Valid claims with a matching middle root.
fn compose(first: Option<Claim>, second: Option<Claim>) -> Option<Claim> {
    first.and_then(|a| {
        second.and_then(|b| {
            if a.end == b.start {
                Some(Claim {
                    start: a.start,
                    end: b.end,
                })
            } else {
                None
            }
        })
    })
}

/// Format an optional Digest as decimal Nat or none.
fn show_opt_digest(value: Option<Digest>) -> String {
    value.map_or_else(|| "none".to_string(), |d| d.0.to_string())
}

fn main() {
    let s0 = fm_put(
        UtxoKey(0),
        Val(5),
        &fm_put(UtxoKey(0), Val(3), &fm_put(UtxoKey(1), Val(7), &fm_empty())),
    );
    let s1 = fm_put(UtxoKey(0), Val(5), &fm_put(UtxoKey(1), Val(7), &fm_empty()));
    let s2 = fm_put(UtxoKey(1), Val(7), &fm_put(UtxoKey(0), Val(5), &fm_empty()));
    let t1 = [Tx::Spend {
        src: UtxoKey(0),
        dst: UtxoKey(1),
    }];
    let t2 = [Tx::Mint {
        key: UtxoKey(2),
        val: Val(5),
    }];
    let v1 = valid(&s0, &t1, &s1);
    let v2 = valid(&s1, &t2, &s2);
    let v12 = compose(v1, v2);
    let same_root = v12.is_some_and(|c| c.start == c.end);
    println!("{}", show_opt_digest(v12.map(|c| c.start)));
    println!("{}", show_opt_digest(v12.map(|c| c.end)));
    println!("{}", if same_root { 1 } else { 0 });
}
