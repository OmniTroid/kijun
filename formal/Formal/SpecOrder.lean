import Cxx.Syntax.Parser
/-! Decl-specifiers after a type name ([dcl.spec.general]/1, MODEL.md 3, S41; `Parse.specsFirst`,
`Parse.memberDefSpecs` in `Cxx/Syntax/Parser.lean`).

- `specsFirst_go_moved`, `specsFirst_shape`: `specsFirst` moves only `static`, `constexpr` and `inline`: the tokens
  of a declaration are either unchanged or those specifiers followed by the rest, so the declaration is parsed as
  the one with them written first, which `takeStatic`, `takeSpecs` and `memberSpec`'s `specs` read as before.
- `specsFirst_punct`: a declaration that starts with a punctuator other than `::` is unchanged. -/
namespace Cxx

namespace Parse

/-- A token `specsFirst` moves. -/
def movedTok (t : Lex.Token) : Prop := ∃ k, t.tok = .keyword k ∧ (k ∈ movedSpecifiers ∨ k ∈ movedWith)

theorem specsFirst_go_moved (member : Bool) (fuel : Nat) : ∀ (named seen : Bool) (kept moved ts : List Lex.Token),
    (∀ t ∈ moved, movedTok t) → ∀ t ∈ (specsFirst.go member fuel named seen kept moved ts).2.1, movedTok t := by
  induction fuel with
  | zero => intro named seen kept moved ts h; simpa [specsFirst.go] using h
  | succ fuel ih =>
    intro named seen kept moved ts h
    unfold specsFirst.go
    repeat' split
    all_goals first
      | exact h
      | exact ih _ _ _ _ _ h
      | (apply ih
         intro u hu
         rcases List.mem_cons.mp hu with rfl | hu
         · refine ⟨_, rfl, ?_⟩
           simp_all [movedSpecifiers, movedWith]
         · exact h u hu)

theorem specsFirst_shape (ts : List Lex.Token) (member : Bool) :
    specsFirst ts member = ts ∨
      ∃ moved rest, moved ≠ [] ∧ (∀ t ∈ moved, movedTok t) ∧ specsFirst ts member = moved ++ rest := by
  unfold specsFirst
  have hm := specsFirst_go_moved member (ts.length + 1) false false [] [] ts (by simp)
  split
  rename_i kept moved rest heq
  split
  · rename_i hany
    right
    refine ⟨moved.reverse, kept.reverse ++ rest, ?_, ?_, by simp⟩
    · intro h0
      have : moved = [] := List.reverse_eq_nil_iff.mp h0
      subst this
      simp at hany
    · intro t ht
      rw [heq] at hm
      exact hm t (List.mem_reverse.mp ht)
  · left; rfl

theorem specsFirst_punct (p : String) (hp : p ≠ "::") (line : Nat) (o : PP.Origin) (rest : List Lex.Token)
    (member : Bool) : specsFirst (⟨.punct p, line, o⟩ :: rest) member = ⟨.punct p, line, o⟩ :: rest := by
  simp [specsFirst, specsFirst.go, hp]

end Parse

end Cxx
