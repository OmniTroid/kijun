import Cxx.Eval.Const
import Cxx.Syntax.Parser
/-! Non-placement new-expressions and delete-expressions of single objects with dynamic storage duration (S63; [expr.new],
[expr.delete], [basic.stc.dynamic], [new.delete.single], [expr.const.core]/2; MODEL.md 3, 9.1, 9.2 and 14). The cheap
properties:

- `unary_delete`, `unary_global_delete`: the parser's delete branch of `unary` is taken at the keyword `delete`, after `::`
  or not (`deleteExpr`); `deleteExpr_array`: `delete [ ]` is an array delete expression (S64; it stopped in S63); S62's `unary_keyword_other`
  is restated in `Formal/PlacementNew.lean` for the keywords other than `delete`.
- `allocParams_ne_placement`: the parameter-type-list `(std::size_t)` S63's new-expressions select is not the non-allocating
  form's, so S62's placement path is unchanged; `usualDealloc_params`: the deallocation function S63 records, if <new>
  declares it, is a global `operator delete(void*, std::size_t)`.
- `whyNot_newObj`, `whyNot_deleteObj`: constant evaluation leaves both nodes to the machine's constant mode, where
  [expr.const.core]/2's new-expression and delete-expression bullets are decided (`NotConstant.newStorage`,
  `NotConstant.deleteStorage`).
- `killOne_other`, `killOne_live`: deallocating an allocation (`kill`) leaves every other allocation as it was and changes
  nothing of the deallocated one but `live`; `leaked_none`: a state none of whose allocations is dynamic, every state of a
  program without a non-placement new-expression, meets no end-of-evaluation check (`leaked`), so the constant mode's
  results are S62's; `termCandidates_constructed`: the termination pass considers only the objects with static storage
  duration it constructed (`State.constructed`), so it never destroys an allocation a new-expression made. -/
namespace Cxx

namespace Parse
open Cxx.Lex (Token Tok)

theorem unary_delete (st : Lookup.State) (fuel : Nat) (k : Nat) (o : PP.Origin) (rest : List Token) :
    unary st (fuel + 1) ({ tok := .keyword "delete", line := k, origin := o } :: rest) = deleteExpr st fuel false rest := by
  simp [unary]

theorem unary_global_delete (st : Lookup.State) (fuel : Nat) (k k' : Nat) (o o' : PP.Origin) (rest : List Token) :
    unary st (fuel + 1) ({ tok := .punct "::", line := k, origin := o } :: { tok := .keyword "delete", line := k', origin := o' } :: rest) =
      deleteExpr st fuel true rest := by
  simp [unary]

/-- Restated in S64: `delete [ ]` is the array delete expression (`Expr.deleteArr`), its operand the cast-expression after the
brackets (before S64 a stop). -/
theorem deleteExpr_array (st : Lookup.State) (fuel : Nat) (g : Bool) (k k' : Nat) (o o' : PP.Origin) (rest : List Token) :
    deleteExpr st (fuel + 1) g ({ tok := .punct "[", line := k, origin := o } :: { tok := .punct "]", line := k', origin := o' } :: rest) =
      (fun (e, ts) => (Expr.deleteArr g e st.len, ts)) <$> castExpr st fuel rest := by
  simp [deleteExpr, isPunct]

end Parse

namespace Elab

theorem allocParams_ne_placement : ([.basic .ulong] : List Ty) ≠ placementParams := by
  simp [placementParams]

theorem usualDealloc_params (env : Env) (p : Nat) (f : Lookup.FunId) (h : env.usualDealloc p = some f) :
    ∃ sig ∈ env.globalFns p "operator delete", sig.fn = f ∧ sig.params = [.ptr false (.basic .void), .basic .ulong] := by
  simp only [Env.usualDealloc, Option.map_eq_some_iff] at h
  obtain ⟨sig, hs, rfl⟩ := h
  have hm := List.mem_of_find?_eq_some hs
  have hp := List.find?_some hs
  exact ⟨sig, hm, rfl, by simpa using hp⟩

theorem whyNot_newObj (t : Target) (L : Layouts) (consts : Consts) (nu : Lookup.VarId → Bool)
    (cw : Lookup.FunId → Bool → NotConstant) (fuel : Nat) (ty : Ty) (c z : Bool) (inits : List (List Nat × TExpr))
    (f d : Option Lookup.FunId) :
    whyNot t L consts nu cw (fuel + 1) (.newObj ty c z inits f d none none .unset) = .constexprCall := by
  simp [whyNot]

theorem whyNot_deleteObj (t : Target) (L : Layouts) (consts : Consts) (nu : Lookup.VarId → Bool)
    (cw : Lookup.FunId → Bool → NotConstant) (fuel : Nat) (ty : Ty) (dt : Option (Lookup.ClassId × Lookup.FunId × Option VCall))
    (p : TExpr) (d : Option Lookup.FunId) :
    whyNot t L consts nu cw (fuel + 1) (.deleteObj ty dt p d) = .constexprCall := by
  simp [whyNot]

theorem newDelete_machine : NotConstant.machine .constexprCall = true := rfl

end Elab

namespace Eval

/-- S69: `killOne`'s fold over a storage root's region allocations touches only them. -/
theorem killRegions_other (l : List Nat) (arr : Array Alloc) (j : Nat) (h : j ∉ l) :
    (l.foldl killRegion arr)[j]? = arr[j]? := by
  induction l generalizing arr with
  | nil => rfl
  | cons x xs ih =>
    simp only [List.foldl_cons]
    have hx : x ≠ j := fun e => h (e ▸ List.mem_cons_self ..)
    have hxs : j ∉ xs := fun m => h (List.mem_cons_of_mem _ m)
    rw [ih _ hxs]
    unfold killRegion
    split
    · simp only [Array.set!]
      exact Array.getElem?_setIfInBounds_ne hx
    · rfl

theorem killRegion_other (arr : Array Alloc) (b j : Nat) (h : b ≠ j) : (killRegion arr b)[j]? = arr[j]? := by
  unfold killRegion
  split
  · simp only [Array.set!]
    exact Array.getElem?_setIfInBounds_ne h
  · rfl

/-- S71: also not the array allocation the killed one's object is the first element of (`Alloc.around`). -/
theorem killOne_other (arr : Array Alloc) (i j : Nat) (h : i ≠ j)
    (hr : ∀ a, arr[i]? = some a → j ∉ a.regions ∧ a.around ≠ some j) :
    (killOne arr i)[j]? = arr[j]? := by
  unfold killOne
  split
  · rename_i a ha
    obtain ⟨hr1, hr2⟩ := hr a ha
    cases hb : a.around with
    | none =>
      simp only
      rw [killRegions_other _ _ _ hr1]
      simp only [Array.set!]
      exact Array.getElem?_setIfInBounds_ne h
    | some b =>
      simp only
      have hbj : b ≠ j := fun e => hr2 (by rw [hb, e])
      rw [killRegion_other _ _ _ hbj, killRegions_other _ _ _ hr1]
      simp only [Array.set!]
      exact Array.getElem?_setIfInBounds_ne h
  · rfl

theorem killOne_live (arr : Array Alloc) (i : Nat) (a : Alloc) (h : arr[i]? = some a) (hr : i ∉ a.regions)
    (hb : a.around = none) :
    (killOne arr i)[i]? = some { a with live := false } := by
  unfold killOne
  rw [h]
  simp only [hb]
  rw [killRegions_other _ _ _ hr]
  simp only [Array.set!]
  have hi : i < arr.size := by
    rcases Nat.lt_or_ge i arr.size with hl | hl
    · exact hl
    · simp [Array.getElem?_eq_none hl] at h
  simp [hi]

theorem leaked_none (s : State) (h : ∀ a ∈ s.allocs, a.dynamic = false) : leaked s = false := by
  unfold leaked
  rw [Array.any_eq_false]
  intro i hi
  simp [h _ (Array.getElem_mem hi)]

theorem termCandidates_constructed (prog : Program) (st : State) (a : Nat) (o : Obj) (h : (a, o) ∈ termCandidates prog st) :
    a ∈ st.constructed := by
  unfold termCandidates at h
  rw [List.mem_filterMap] at h
  obtain ⟨b, hb, hf⟩ := h
  split at hf
  · cases hf
  · split at hf <;> (try split at hf) <;> (try split at hf) <;> (try split at hf) <;> simp_all

end Eval

end Cxx
