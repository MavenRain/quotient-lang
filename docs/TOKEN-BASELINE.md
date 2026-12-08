# Token baseline (S16)

This file compares the tokens of the worked examples G1 to G5 in
quotient-lang, Python and Rust (PLAN row A6). The counts in this file are
an offline estimate: ceil(bytes / 4) of each file (Q-S16-1 (a)). They are
not tokenizer counts. The API route (`make tokens`: the Anthropic
`count_tokens` endpoint with the newest Claude model, Q-S16-1 (a)) is not
run: it needs an API Console key. `make check` checks the file hashes and
the estimate block in this file, with no key and no network (Q-S16-3 (a)).

Status: the estimate is from 2026-12-07 (`build/tokcount --estimate`). The
API route is not run.

## The task

Each G is one worked example of `skills/quotient-lang/SKILL.md` (S15). The
3 programs of a G do the same task and print the same lines (Q-S16-2 (a)):

| G | task | eval rows |
| :--- | :--- | :--- |
| G1 | a transfer on a ledger (guest mode) | `paidOnce`, `paidTwice`, `overdrawn` |
| G2 | a UTxO spend (kit mode) | `moved`, `spent`, `spentTwice` |
| G3 | a mempool merge (kit mode) | `hasMint`, `hasSpend`, `hasOther` |
| G4 | a BLS quorum (guest mode) | `aggSigs`, `quorumBoth`, `quorumOne` |
| G5 | a rollup of two Valid claims (kit mode) | `rootStart`, `rootEnd`, `sameRoot` |

## The files

- `examples/skill/g1-transfer.lang` to `g5-rollup.lang`: the quotient-lang
  programs (S15). The count is of the `.lang` file only.
- `test/baseline/g1-transfer.py` to `g5-rollup.py`: the same tasks in
  Python, with the standard library only.
- `test/baseline/rust/src/bin/g1.rs` to `g5.rs`: the same tasks in Rust, 1
  crate (`quotient-baseline`) with 5 bins and no dependency. `Cargo.lock`
  has 1 package.

Each Python and each Rust program prints the 3 eval lines of its G in the
order of the table. The lines must be equal, byte for byte, to the output
of `langc eval` (G1 and G4) or `langc --kit eval` (G2, G3 and G5). `make
baseline` checks this with no key and no network (Q-S16-4 (a)). `make
tokens` runs the same check before submitting API requests.

## The method

- Estimate: `build/tokcount --estimate` reads the full text of each file,
  comments included. The estimate of a file is ceil(bytes / 4), that is
  (bytes + 3) / 4 in integers (Q-S16-1 (a)). It needs no key and no
  network. An estimate is not a tokenizer count: it has no model and no
  message frame.
- Request (the API route): `POST /v1/messages/count_tokens` with 1 user
  message. The message is the full text of 1 file, comments included. The
  reply is `{"input_tokens": N}`.
- Model (the API route): the model with the newest `created_at` in the
  reply of `GET /v1/models` on the run date (Q-S16-1 (a)).
- Frame (the API route): N includes the tokens of the message frame. Thus
  `make tokens` also counts a fixed 1-byte message, `x`. The net count of
  a file is N minus the count of that message.
- Ratios: each ratio divides 2 estimates now (2 net counts on the API
  route), half up, with 2 decimals. One line gives each Python file and
  each Rust file over the quotient-lang file of the same G. The last 2
  lines give the sum of each language over the sum of the 5 quotient-lang
  files. Each file is a full alternative, thus the table has no total row.
- Hashes: the SHA-256 of each counted file. The token rows of
  `test/gate.sh` (in `make check`) run `build/tokcount --check
  docs/TOKEN-BASELINE.md`. Each hash in the table must be the hash of the
  file now. The token rows also compare the lines between the markers
  with the output of `build/tokcount --estimate`. Thus a changed program
  fails the gate until a new estimate block replaces the old one.

## The run

The estimate: from the repo root, offline, with no key:

```
build/tokcount --estimate
```

The output is the block between the markers below, byte for byte.

The output check: from the repo root, with no key and no network:

```
make baseline
```

The rule builds the Rust crate (`RUST_BUILD`, by default `cargo build
--locked --offline -j 2`), runs the 15 eval rows and the 10 programs, and
compares each output with the `langc eval` output of its G. The rule uses
the executable paths reported by Cargo. It prints `token outputs: 10 of 10`.
Each run prints its own artifact directory under `build/tokens/`.

The API route (not run; it needs an API Console key): from the repo root,
outside the sandbox, with `ANTHROPIC_API_KEY` set:

```
make tokens
```

The rule does these steps:

1. It runs the same output check as `make baseline`.
2. It gets the model list and selects the model (`build/tokcount --model`).
3. It sends 1 request for the frame message and 1 request for each of the
   15 files (`build/tokcount --request` makes each body). It keeps each
   reply in the run directory printed on the `token artifacts` line.
4. It writes `table.md` there using `build/tokcount --table`.

Now the lines between the markers below come from `build/tokcount
--estimate`. On the API route, step 4 replaces them.

## The table

Model: none (an offline estimate). Date: 2026-12-07.

<!-- tokcount begin -->
| file | bytes | estimate | sha256 |
| :--- | ---: | ---: | :--- |
| examples/skill/g1-transfer.lang | 1533 | 384 | a82be18037502abafeb7540ebfb62703b039f14beccd7830967c1257c103254b |
| test/baseline/g1-transfer.py | 2207 | 552 | b1d391e85ad3264ba04863b4db01aa7a1ccd07b45026feeb8680e1e92b4b8c1b |
| test/baseline/rust/src/bin/g1.rs | 3072 | 768 | c83e4f727422eb0fc1ef35316e67bea6a6f550af535fbb48a507e62559abe22c |
| examples/skill/g2-utxo.lang | 1568 | 392 | 9031ac5a5c23a0a227ceb541d28bd790cdf241b4623c00ea0903f9e990357a5f |
| test/baseline/g2-utxo.py | 1394 | 349 | 792f516507ecbd957234428185a3c74349e82ee42c976f270c99df243708e2d9 |
| test/baseline/rust/src/bin/g2.rs | 2463 | 616 | b79d9a674b65e1507cda4131871027065b480082d6b49103f2392dbdeaaf5010 |
| examples/skill/g3-mempool.lang | 2126 | 532 | 331b71ce7a05492987a5e81bf29b1e957227f3b668cf9d7e334903a043435635 |
| test/baseline/g3-mempool.py | 1299 | 325 | a103b975dbe31d69c6ec62b11db34757b9152a60a1842e730870f2c1a658384e |
| test/baseline/rust/src/bin/g3.rs | 2406 | 602 | 3196b2cf0ef0860d73f67ee575cea7dd6a8e4462f140239fd3bff73407058bdc |
| examples/skill/g4-quorum.lang | 1646 | 412 | cfd9837e9576b2bc123b8e4bf84a2d0aee0fb05cc2a847ffcb3e05d4b86c6c07 |
| test/baseline/g4-quorum.py | 1147 | 287 | 56fda694bae418758f5726c05c41c8ab8a2dfd68439685f34f06c206d8cf42a6 |
| test/baseline/rust/src/bin/g4.rs | 1760 | 440 | 9bc8bb0b64ee79b1d99307ce63c39cc151080b2ef7cbe76aedec49e4c3f37ae8 |
| examples/skill/g5-rollup.lang | 2711 | 678 | cad0847637ad6300844a9f0a119082e9ac70f51b2cd18c8247fb46ba2f6cd991 |
| test/baseline/g5-rollup.py | 2516 | 629 | c67d9c85a4922ddf4ba3803696c36edac313da04247607f452b378f067ec9704 |
| test/baseline/rust/src/bin/g5.rs | 4028 | 1007 | e0080bb1d650542a895a990251e5ae57cf7e1ea5a7aa26876622e3def3e79b83 |

estimate: ceil(bytes / 4) of each file; this is not a tokenizer count.

ratio of the estimates (test/baseline/g1-transfer.py over examples/skill/g1-transfer.lang): 1.44
ratio of the estimates (test/baseline/rust/src/bin/g1.rs over examples/skill/g1-transfer.lang): 2.00
ratio of the estimates (test/baseline/g2-utxo.py over examples/skill/g2-utxo.lang): 0.89
ratio of the estimates (test/baseline/rust/src/bin/g2.rs over examples/skill/g2-utxo.lang): 1.57
ratio of the estimates (test/baseline/g3-mempool.py over examples/skill/g3-mempool.lang): 0.61
ratio of the estimates (test/baseline/rust/src/bin/g3.rs over examples/skill/g3-mempool.lang): 1.13
ratio of the estimates (test/baseline/g4-quorum.py over examples/skill/g4-quorum.lang): 0.70
ratio of the estimates (test/baseline/rust/src/bin/g4.rs over examples/skill/g4-quorum.lang): 1.07
ratio of the estimates (test/baseline/g5-rollup.py over examples/skill/g5-rollup.lang): 0.93
ratio of the estimates (test/baseline/rust/src/bin/g5.rs over examples/skill/g5-rollup.lang): 1.49
ratio of the estimates (the 5 Python files over the 5 quotient-lang files): 0.89
ratio of the estimates (the 5 Rust files over the 5 quotient-lang files): 1.43
<!-- tokcount end -->

Result: for the 5 G together, the estimate of the Python files is 0.89
times the estimate of the quotient-lang files, and the estimate of the
Rust files is 1.43 times the estimate of the quotient-lang files.

## Notes

- Laws: each `.lang` file includes the laws of its G, and `langc check`
  accepts them. The Python and Rust copies have the task only: they have
  no law code and they do not prove the laws (Q-S16-2 (a)). Thus each
  ratio compares a program with its laws to a program without them.
- Versions: the estimate uses no tool version; it reads only the bytes of
  the files. On the API route, the `python3`, `rustc` and `cargo`
  versions come from `versions.txt` in the run directory.
- A `make tokens` run that replaces the estimate block must also remove
  the estimate compare of the token rows of `test/gate.sh`.
- Run `make tokens` outside the sandbox: it calls the network.
