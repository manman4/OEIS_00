# A022825Lean

This Lean 4 project proves the following enumeration theorem related to
[OEIS A022825](https://oeis.org/A022825).

For every natural number `n`, the number of permutations `sigma` of
`{1, ..., n}` satisfying

```text
sigma(k) mod sigma(k+1) < sigma(k+1) mod sigma(k+2)
```

for all `1 <= k <= n - 2` is `A022825(n + 1)`.  A022825 is characterized on
the positive integers by

```text
a(1) = 1,
a(N) = sum_{j=2..N} a(floor(N / j))    for N > 1.
```

## Formal result

`RemainderPermutation n` is the finite type of the permutations in the
statement, and `a022825 N` is the finite cardinality of strict divisor chains
bounded by `N`.  The top-level theorem is

```lean
theorem remainderPermutation_card_eq_a022825 (n : Nat) :
    Fintype.card (RemainderPermutation n) = a022825 (n + 1)
```

The project also proves

```lean
@[simp] theorem a022825_one : a022825 1 = 1

theorem a022825_recurrence (N : Nat) (hN : 1 < N) :
    a022825 N = ∑ j ∈ Finset.Icc 2 N, a022825 (N / j)
```

and a uniqueness theorem showing that these two equations characterize
`a022825` on all positive natural numbers.

## Proof outline

The proof covers all natural numbers. For $`n=0`$, the empty permutation
corresponds to the empty chain and contributes $`a(1)=1`$.

1. Decompose each valid permutation into nontrivial rotated blocks followed
   by a possibly empty identity tail. Record each block by the position
   immediately after it. For example, a block ending at position $`n`$ has
   endpoint $`n+1`$.
2. These endpoints form a strictly increasing divisor chain. The identity
   permutation gives the empty chain. Every nonempty chain starts at
   $`3`$ or higher, and each endpoint divides the next.
3. Conversely, rotate each interval between successive boundaries one
   position to the right, starting with boundary $`1`$. Leave the tail
   fixed. This gives a bijection between chains and valid permutations.
4. For $`N \gt 1`$, choose a multiplier $`2 \le j \le N`$ and a chain
   bounded by $`\lfloor N/j\rfloor`$. If the chain is nonempty, append
   its last entry multiplied by $`j`$. If it is empty, return the empty
   chain for $`j=2`$ and the singleton $`[j]`$ for $`j \ge 3`$. This second
   bijection proves the recurrence.
5. Strong induction proves uniqueness on the positive integers.

Two lemmas correspond to details in the [proof note](../022825_remainder_permutations_proof.md).

- `RemainderPermutation.existsUnique_missing_remainder` proves (1) for
  $`n \ge 1`$. Exactly one value $`h`$ in $`0, \ldots, n-1`$ is missing.
  With zero-based indices, entry $`i`$ is $`i`$ for $`i \lt h`$ and
  $`i+1`$ otherwise.
- `divisor_gap_of_three_le` proves $`a+3 \le 2a \le b`$ for endpoints
  $`3 \le a \lt b`$ with $`a \mid b`$. Thus every rotated block after
  the first has length at least three. The first can have length two.

## Reproducible build

Lean and Mathlib are pinned to `v4.27.0`. From the directory containing
`lakefile.toml`, use the checked-in `lake-manifest.json` to fetch the
required cache entries, build the proof, and audit 13 selected declarations.

```sh
lake exe cache get \
  Mathlib.Data.Finset.Sort \
  Mathlib.Data.Fintype.BigOperators \
  Mathlib.Data.Fintype.List \
  Mathlib.Data.Fintype.Powerset \
  Mathlib.Order.Interval.Finset.Nat &&
lake build +A022825Lean.AxiomAudit
```

For subsequent checks with the same dependencies, run just
`lake build +A022825Lean.AxiomAudit`.

The audit reports only Lean/Mathlib's standard axioms `propext`,
`Classical.choice`, and `Quot.sound`.  The project contains no `sorry`, custom
axioms, or bounded computation used in place of the theorem.

All project paths are relative, so the `A022825Lean` directory can be moved as
a unit and built in another location.
