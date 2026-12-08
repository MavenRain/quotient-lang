//! G4: a BLS quorum (g4-quorum.lang).
//!
//! agg joins a bag of signatures with sig_mul (logical or) starting from
//! sig_one (false). There are two nodes, and a quorum is a set that holds
//! both nodes.
use std::collections::BTreeSet;
use std::iter::once;

#[derive(Clone, Copy, Eq, Ord, PartialEq, PartialOrd)]
enum Node {
    Zero,
    One,
}

#[derive(Clone, Copy)]
struct Sig(bool);

const SIG_ONE: Sig = Sig(false);

/// Combine two bit signatures with logical or.
fn sig_mul(a: Sig, b: Sig) -> Sig {
    Sig(a.0 || b.0)
}

/// Make a singleton bag of signatures.
fn bag_of(sig: Sig) -> Vec<Sig> {
    vec![sig]
}

/// Combine two signature bags.
fn bag_op(left: &[Sig], right: &[Sig]) -> Vec<Sig> {
    [left, right].concat()
}

/// Fold a bag of signatures with sig_mul from sig_one.
fn agg(bag: &[Sig]) -> Sig {
    bag.iter().copied().fold(SIG_ONE, sig_mul)
}

/// Make a singleton node set.
fn pfin_of(node: Node) -> BTreeSet<Node> {
    once(node).collect()
}

/// Merge two node sets.
fn union(left: &BTreeSet<Node>, right: &BTreeSet<Node>) -> BTreeSet<Node> {
    left.union(right).copied().collect()
}

/// Return true when both nodes are in the set.
fn quorum(nodes: &BTreeSet<Node>) -> bool {
    nodes.contains(&Node::Zero) && nodes.contains(&Node::One)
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
    let sigs = bag_op(&bag_of(Sig(false)), &bag_of(Sig(true)));
    let both = union(&pfin_of(Node::Zero), &pfin_of(Node::One));
    let one = pfin_of(Node::One);
    println!("{}", show_bit(agg(&sigs).0));
    println!("{}", show_bit(quorum(&both)));
    println!("{}", show_bit(quorum(&one)));
}
