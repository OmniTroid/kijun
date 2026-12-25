import Formal.Binding
/-! Properties of lookup sets and their merge ([class.member.lookup]/3 to /5; `Cxx/Sema/Lookup.lean`,
`LSet.merge`, `lookupSet`).
- `merge_empty`: merging an empty lookup set changes nothing (/5, first case).
- `empty_merge`: merging a non-empty set into an empty one copies it (/5, its converse).
- `lookupSet_own`: a declaration the search in the class itself finds is the result, whatever the
  base classes have (/3).
- `lookupSet_chain`: where every class has at most one direct base class, the declaration set of the
  lookup set is what the search finds in the nearest class of the chain of bases that declares the
  name (`nearestDecl`), the nearest-first answer of the lookup before S15, so single inheritance is
  unchanged. -/
namespace MemberLookupProps
open Cxx Cxx.Lookup Cxx.Query BindingProps

theorem merge_empty (s : LSet) : s.merge {} = s := by
  simp [LSet.merge]

theorem empty_merge (b : LSet) (h : b.subs ≠ []) : ({} : LSet).merge b = b := by
  rcases hb : b.subs with _ | ⟨x, xs⟩
  · exact absurd hb h
  · simp [LSet.merge, hb]

theorem lookupSet_own (s : Read → Log) (bases : ClassId → List ClassId) (find : ClassId → Q (Option Found))
    (fuel : Nat) (x : ClassId) (f : Found) (h : run s (find x) = some f) :
    run s (lookupSet bases find (fuel + 1) x) = { decls := some f, subs := [[]] } := by
  simp only [lookupSet]
  rw [run_bind, h]
  rfl

/-- The nearest-first search: the first class on the chain of single bases whose search finds the
name. -/
def nearestDecl (s : Read → Log) (bases : ClassId → List ClassId) (find : ClassId → Q (Option Found)) :
    Nat → ClassId → Option Found
  | 0, _ => none
  | fuel + 1, x =>
    match run s (find x) with
    | some f => some f
    | none => match bases x with
      | [b] => nearestDecl s bases find fuel b
      | _ => none

/-- A lookup set of at most one subobject. -/
def Single (r : LSet) : Prop := r = {} ∨ ∃ f p, r = { decls := some f, subs := [p] }

theorem lookupSet_chain (s : Read → Log) (bases : ClassId → List ClassId) (find : ClassId → Q (Option Found))
    (hb : ∀ x, (bases x).length ≤ 1) :
    ∀ (fuel : Nat) (x : ClassId), Single (run s (lookupSet bases find fuel x)) ∧
      (run s (lookupSet bases find fuel x)).decls = nearestDecl s bases find fuel x
  | 0, _ => by
    simp only [lookupSet, nearestDecl, run_pure]
    exact ⟨Or.inl rfl, by first | rfl | trivial⟩
  | fuel + 1, x => by
    simp only [lookupSet, nearestDecl]
    rw [run_bind]
    cases hx : run s (find x) with
    | some f => exact ⟨.inr ⟨f, [], rfl⟩, rfl⟩
    | none =>
      simp only
      have hlen := hb x
      cases hbx : bases x with
      | nil =>
        simp only [List.zipIdx_nil, mergeBases, run_pure]
        exact ⟨Or.inl rfl, by first | rfl | trivial⟩
      | cons b rest =>
        cases rest with
        | cons _ _ => rw [hbx] at hlen; simp at hlen
        | nil =>
          simp only [List.zipIdx_cons, List.zipIdx_nil, mergeBases]
          rw [run_bind, run_pure]
          obtain ⟨hs, hd⟩ := lookupSet_chain s bases find hb fuel b
          rcases hs with he | ⟨g, p, he⟩
          · rw [he] at hd ⊢
            refine ⟨.inl ?_, ?_⟩
            · simp [LSet.merge, LSet.under]
            · simp [LSet.merge, LSet.under] at hd ⊢
              exact hd
          · rw [he] at hd ⊢
            have hne : (({ decls := some g, subs := [p] } : LSet).under 0).subs ≠ [] := by simp [LSet.under]
            rw [empty_merge _ hne]
            exact ⟨.inr ⟨g, 0 :: p, rfl⟩, hd⟩

end MemberLookupProps
