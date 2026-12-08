"""G2: a UTxO spend (g2-utxo.lang).

Mint makes an output with value 5, and Spend moves the value of an output
to a different key. A second spend of the same output gives None.
"""
from collections import namedtuple

Mint = namedtuple("Mint", "key val")
Spend = namedtuple("Spend", "src dst")


def chk(n):
    """Return None when n is 0, else n."""
    if n == 0:
        return None
    return n


def step(state, tx):
    """Run one Mint or Spend transaction on the UTxO state."""
    if isinstance(tx, Mint):
        next_state = dict(state)
        next_state[tx.key] = tx.val
        return next_state
    v = state.get(tx.src, 0)
    c = chk(v)
    if c is None:
        return None
    next_state = dict(state)
    next_state[tx.src] = 0
    next_state[tx.dst] = c
    return next_state


def value_at(key, trace):
    """Run trace from the zero state and read Utxo(key)."""
    state = {}
    for tx in trace:
        state = step(state, tx)
        if state is None:
            return None
    return state.get(key, 0)


def show_maybe_nat(value):
    """Format a kit Maybe Nat result as decimal Nat or none."""
    if value is None:
        return "none"
    return str(value)


t_spend = (Mint(0, 5), Spend(0, 1))
t_twice = t_spend + (Spend(0, 2),)
print(show_maybe_nat(value_at(1, t_spend)))
print(show_maybe_nat(value_at(0, t_spend)))
print(show_maybe_nat(value_at(2, t_twice)))
