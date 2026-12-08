"""G3: a mempool merge (g3-mempool.lang).

A mempool is a finite set of authorized transactions. A merge does not
depend on pool order, and a transaction in both pools keeps one copy.
"""
from collections import namedtuple

Mint = namedtuple("Mint", "key val")
Spend = namedtuple("Spend", "src dst")
AuthTx = namedtuple("AuthTx", "body")


def witness_ok(body, witness):
    """Check whether witness authorizes body."""
    return body is not None and witness >= 0


def auth_tx(body):
    """Build an authorized transaction with witness 0."""
    if not witness_ok(body, 0):
        return None
    return AuthTx(body)


def pfin_of(item):
    """Make a singleton mempool."""
    return frozenset((item,))


def merge(pool_a, pool_b):
    """Merge two mempools as a set union."""
    return pool_a | pool_b


def show_bit(flag):
    """Format a Sum Unit Unit flag in langc normal form."""
    if flag:
        return "inr unit"
    return "inl unit"


mint0 = auth_tx(Mint(0, 5))
mint1 = auth_tx(Mint(1, 7))
spend0 = auth_tx(Spend(0, 1))
pool1 = merge(pfin_of(mint0), pfin_of(mint1))
pool2 = merge(pfin_of(mint1), pfin_of(spend0))
other = auth_tx(Mint(2, 5))
print(show_bit(mint0 in merge(pool1, pool2)))
print(show_bit(spend0 in merge(pool2, pool1)))
print(show_bit(other in merge(pool1, pool2)))
