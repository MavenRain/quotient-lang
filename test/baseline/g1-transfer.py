"""G1: a transfer on a ledger (g1-transfer.lang).

Each account starts with 2 units. Pay moves 1 unit from the sender to the
receiver, and debit gives None when the sender has 0 units. A ledger keeps
the start balance and the trace of transfers.
"""
from collections import namedtuple

Pay = namedtuple("Pay", "src dst")
Ledger = namedtuple("Ledger", "init trace")


def debit(n):
    """Subtract 1 unit, or return None when the balance is 0."""
    if n == 0:
        return None
    return n - 1


def step_pay(state, init, tx):
    """Apply one transfer to the ledger state."""
    x = state.get(tx.src, init)
    y = state.get(tx.dst, init)
    d = debit(x)
    if d is None:
        return None
    next_state = dict(state)
    next_state[tx.src] = d
    next_state[tx.dst] = y + 1
    return next_state


def eval_ledger(ledger):
    """Run the trace from the initial state."""
    state = {}
    for tx in ledger.trace:
        state = step_pay(state, ledger.init, tx)
        if state is None:
            return None
    return state


def apply_tx(ledger, tx):
    """Append one transfer at the end of the ledger trace."""
    return Ledger(ledger.init, ledger.trace + (tx,))


def bal(ledger, account):
    """Read the balance of account from the result state."""
    state = eval_ledger(ledger)
    if state is None:
        return None
    return state.get(account, ledger.init)


def app(head, arg):
    """Format a constructor application in langc normal form."""
    if " " in arg:
        return "%s (%s)" % (head, arg)
    return "%s %s" % (head, arg)


def show_size(n):
    """Format a Size value as sz0 or nested szS applications."""
    text = "sz0"
    for _ in range(n):
        text = app("szS", text)
    return text


def show_maybe_size(value):
    """Format a Maybe Size value in langc normal form."""
    if value is None:
        return "none"
    return app("some", show_size(value))


pay0 = Pay(0, 1)
start = Ledger(2, ())


def pay(ledger):
    """Apply the fixed transfer pay0 to ledger."""
    return apply_tx(ledger, pay0)


print(show_maybe_size(bal(pay(start), 1)))
print(show_maybe_size(bal(pay(pay(start)), 1)))
print(show_maybe_size(bal(pay(pay(pay(start))), 1)))
