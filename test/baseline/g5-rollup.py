"""G5: a rollup of two Valid claims (g5-rollup.lang).

A claim holds the start and end Merkle roots of a trace between two stores.
compose joins two claims when the end root of the first claim equals the
start root of the second claim. The families have no step, so each trace
keeps the store unchanged.
"""
from collections import namedtuple
from functools import reduce

Spend = namedtuple("Spend", "src dst")
Mint = namedtuple("Mint", "key val")
Claim = namedtuple("Claim", "start end")

U64_LIMIT = 1 << 64
EMPTY_DIGEST = 0


def digest_add(x, y):
    """Add two u64 digests, returning x on overflow (kit natAdd fallback)."""
    total = x + y
    if total < U64_LIMIT:
        return total
    return x


def store_leaf(key, val):
    """Hash one key-value entry into a leaf digest."""
    _ = key
    return digest_add(val, 1)


def node_digest(a, b):
    """Combine a leaf digest a with the right subtree digest b."""
    return digest_add(digest_add(a, digest_add(a, a)), digest_add(b, 1))


def fm_empty():
    """Return an empty key-value store."""
    return {}


def fm_put(key, val, store):
    """Return a copy of store with key mapped to val."""
    next_store = dict(store)
    next_store[key] = val
    return next_store


def store_root(store):
    """Fold canonical ascending entries from right into the Merkle root."""
    entries = sorted(store.items())
    return reduce(
        lambda acc, item: node_digest(store_leaf(item[0], item[1]), acc),
        reversed(entries),
        EMPTY_DIGEST,
    )


def eval_trace(trace, store):
    """Run a trace whose families have no step: keep the store."""
    _ = trace
    return dict(store)


def valid(before, trace, after):
    """Build a Valid claim when running trace on before gives after."""
    if eval_trace(trace, before) != after:
        return None
    return Claim(store_root(before), store_root(after))


def compose(first, second):
    """Join two Valid claims with a matching middle root."""
    if first is None or second is None or first.end != second.start:
        return None
    return Claim(first.start, second.end)


s0 = fm_put(0, 5, fm_put(0, 3, fm_put(1, 7, fm_empty())))
s1 = fm_put(0, 5, fm_put(1, 7, fm_empty()))
s2 = fm_put(1, 7, fm_put(0, 5, fm_empty()))
t1 = (Spend(0, 1),)
t2 = (Mint(2, 5),)
v1 = valid(s0, t1, s1)
v2 = valid(s1, t2, s2)
v12 = compose(v1, v2)
print(v12.start if v12 is not None else "none")
print(v12.end if v12 is not None else "none")
print(1 if v12 is not None and v12.start == v12.end else 0)
