import A022825Lean.Main

/-!
Audit 13 selected declarations, including the two supplementary results from
the proof note. The main library does not import this module.
-/

namespace A022825Lean

#print axioms RemainderPermutation.existsUnique_missing_remainder
#print axioms divisor_gap_of_three_le
#print axioms IsValidSuffix.exists_blocks
#print axioms blocksFrom_injective
#print axioms RemainderPermutation.exists_divisorChain
#print axioms DivisorChain.toRemainderPermutation_injective
#print axioms DivisorChain.toRemainderPermutation_surjective
#print axioms divisorChainEquivRemainderPermutation
#print axioms chainStepEquivChainList
#print axioms a022825_one
#print axioms a022825_recurrence
#print axioms eq_a022825_of_one_recurrence
#print axioms remainderPermutation_card_eq_a022825

end A022825Lean
