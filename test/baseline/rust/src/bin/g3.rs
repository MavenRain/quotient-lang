//! G3: a mempool merge (g3-mempool.lang).
//!
//! A mempool is a finite set of authorized transactions. A merge does not
//! depend on pool order, and a transaction in both pools keeps one copy.
use std::collections::BTreeSet;

#[derive(Clone, Copy, Eq, Ord, PartialEq, PartialOrd)]
struct UtxoKey(u64);

#[derive(Clone, Copy, Eq, Ord, PartialEq, PartialOrd)]
struct Amount(u64);

#[derive(Clone, Copy)]
struct Witness(u64);

#[derive(Clone, Copy, Eq, Ord, PartialEq, PartialOrd)]
enum Body {
    Mint { key: UtxoKey, val: Amount },
    Spend { src: UtxoKey, dst: UtxoKey },
}

#[derive(Clone, Copy, Eq, Ord, PartialEq, PartialOrd)]
struct AuthTx(Body);

type Mempool = BTreeSet<AuthTx>;

/// Check whether witness authorizes body.
fn witness_ok(_body: Body, witness: Witness) -> bool {
    witness.0 == 0
}

/// Build an authorized transaction with witness 0.
fn auth_tx(body: Body) -> Option<AuthTx> {
    if witness_ok(body, Witness(0)) {
        Some(AuthTx(body))
    } else {
        None
    }
}

/// Make a singleton mempool from an authorized transaction.
fn pfin_of(item: Option<AuthTx>) -> Mempool {
    item.into_iter().collect()
}

/// Merge two mempools as a set union.
fn merge(pool_a: &Mempool, pool_b: &Mempool) -> Mempool {
    pool_a.union(pool_b).copied().collect()
}

/// Check whether an authorized transaction is in pool.
fn mempool_in(item: Option<AuthTx>, pool: &Mempool) -> bool {
    item.is_some_and(|tx| pool.contains(&tx))
}

/// Format a Sum Unit Unit value in langc normal form.
fn show_bit(flag: bool) -> &'static str {
    if flag {
        "inr unit"
    } else {
        "inl unit"
    }
}

fn main() {
    let mint0 = auth_tx(Body::Mint {
        key: UtxoKey(0),
        val: Amount(5),
    });
    let mint1 = auth_tx(Body::Mint {
        key: UtxoKey(1),
        val: Amount(7),
    });
    let spend0 = auth_tx(Body::Spend {
        src: UtxoKey(0),
        dst: UtxoKey(1),
    });
    let other = auth_tx(Body::Mint {
        key: UtxoKey(2),
        val: Amount(5),
    });
    let pool1 = merge(&pfin_of(mint0), &pfin_of(mint1));
    let pool2 = merge(&pfin_of(mint1), &pfin_of(spend0));
    let merged_12 = merge(&pool1, &pool2);
    let merged_21 = merge(&pool2, &pool1);
    println!("{}", show_bit(mempool_in(mint0, &merged_12)));
    println!("{}", show_bit(mempool_in(spend0, &merged_21)));
    println!("{}", show_bit(mempool_in(other, &merged_12)));
}
