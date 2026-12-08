"""G4: a BLS quorum (g4-quorum.lang).

agg joins a bag of signatures with sig_mul (logical or) starting from
sig_one (False). There are two nodes, and a quorum is a set that holds
both nodes.
"""
from functools import reduce

NODE_ZERO = False
NODE_ONE = True
SIG_ONE = False


def sig_mul(a, b):
    """Combine two bit signatures with logical or."""
    return a or b


def bag_of(sig):
    """Make a singleton bag of signatures."""
    return (sig,)


def bag_op(left, right):
    """Combine two signature bags."""
    return left + right


def agg(bag):
    """Fold a bag of signatures with sig_mul from sig_one."""
    return reduce(sig_mul, bag, SIG_ONE)


def quorum(nodes):
    """Return True when both nodes are in the set."""
    return NODE_ZERO in nodes and NODE_ONE in nodes


def show_bit(flag):
    """Format a Sum Unit Unit value in langc normal form."""
    if flag:
        return "inr unit"
    return "inl unit"


sigs = bag_op(bag_of(False), bag_of(True))
both = frozenset((NODE_ZERO,)) | frozenset((NODE_ONE,))
one = frozenset((NODE_ONE,))
print(show_bit(agg(sigs)))
print(show_bit(quorum(both)))
print(show_bit(quorum(one)))
