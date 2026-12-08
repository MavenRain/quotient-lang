//! G1: a transfer on a ledger (g1-transfer.lang).
//!
//! Each account starts with 2 units. Pay moves 1 unit from the sender to the
//! receiver, and debit gives None when the sender has 0 units. A ledger keeps
//! the start balance and the trace of transfers.
use std::collections::BTreeMap;
use std::iter::once;

#[derive(Clone, Copy, Eq, Ord, PartialEq, PartialOrd)]
struct Account(u64);

#[derive(Clone, Copy)]
struct Balance(u64);

#[derive(Clone, Copy)]
struct Pay {
    src: Account,
    dst: Account,
}

struct Ledger {
    init: Balance,
    trace: Vec<Pay>,
}

/// Subtract 1 unit, or return None when the balance is 0.
fn debit(n: Balance) -> Option<Balance> {
    n.0.checked_sub(1).map(Balance)
}

/// Return a copy of state with account mapped to balance.
fn put_bal(
    state: &BTreeMap<Account, Balance>,
    account: Account,
    balance: Balance,
) -> BTreeMap<Account, Balance> {
    state
        .iter()
        .map(|(&k, &v)| (k, v))
        .chain(once((account, balance)))
        .collect()
}

/// Apply one transfer to the ledger state.
fn step_pay(
    state: &BTreeMap<Account, Balance>,
    init: Balance,
    tx: Pay,
) -> Option<BTreeMap<Account, Balance>> {
    let x = state.get(&tx.src).map_or(init, |&v| v);
    let y = state.get(&tx.dst).map_or(init, |&v| v);
    debit(x).map(|d| {
        let updated = put_bal(state, tx.src, d);
        put_bal(&updated, tx.dst, Balance(y.0 + 1))
    })
}

/// Append one transfer at the end of the ledger trace.
fn apply_tx(ledger: &Ledger, tx: Pay) -> Ledger {
    Ledger {
        init: ledger.init,
        trace: [ledger.trace.as_slice(), &[tx]].concat(),
    }
}

/// Run the trace from the initial state and read the balance of account.
fn bal(ledger: &Ledger, account: Account) -> Option<Balance> {
    let result = ledger.trace.iter().try_fold(BTreeMap::new(), |state, &tx| {
        step_pay(&state, ledger.init, tx)
    });
    result.map(|state| state.get(&account).map_or(ledger.init, |&v| v))
}

/// Format a constructor application in langc normal form.
fn app(head: &str, arg: &str) -> String {
    if arg.contains(' ') {
        format!("{head} ({arg})")
    } else {
        format!("{head} {arg}")
    }
}

/// Format a Size value as sz0 or nested szS applications.
fn show_size(n: Balance) -> String {
    (0..n.0).fold("sz0".to_string(), |text, _| app("szS", &text))
}

/// Format a Maybe Size value in langc normal form.
fn show_maybe_size(value: Option<Balance>) -> String {
    value.map_or_else(|| "none".to_string(), |n| app("some", &show_size(n)))
}

fn main() {
    let pay0 = Pay {
        src: Account(0),
        dst: Account(1),
    };
    let start = Ledger {
        init: Balance(2),
        trace: Vec::new(),
    };
    let once_paid = apply_tx(&start, pay0);
    let twice_paid = apply_tx(&once_paid, pay0);
    let overdrawn = apply_tx(&twice_paid, pay0);
    println!("{}", show_maybe_size(bal(&once_paid, Account(1))));
    println!("{}", show_maybe_size(bal(&twice_paid, Account(1))));
    println!("{}", show_maybe_size(bal(&overdrawn, Account(1))));
}
