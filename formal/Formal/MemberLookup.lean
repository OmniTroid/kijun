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
  unchanged.
- `merge_self`: merging a lookup set with itself changes nothing (/5, the shared declaration set and
  the union of the subobject sets), so a declaration reached through one virtual base class by
  several paths, one subobject ([class.mi]/6), gives the lookup set of that one subobject (/8).
- `under_nonvirtual`, `isBaseSub_nonvirtual`, `subOf_nonvirtual`: without virtual base classes a
  subobject is its path of base-specifiers, as before S16: a base's subobject through base-specifier
  `k` is `k` followed by its path, one is a base class subobject of another exactly when its path
  extends the other's, and the subobject a path reaches is that path. -/
namespace MemberLookupProps
open Cxx Cxx.Lookup Cxx.Query BindingProps

theorem merge_empty (isBase : Access.Sub → Access.Sub → Bool) (s : LSet) : s.merge isBase {} = s := by
  simp [LSet.merge]

theorem empty_merge (isBase : Access.Sub → Access.Sub → Bool) (b : LSet) (h : b.subs ≠ []) :
    ({} : LSet).merge isBase b = b := by
  rcases hb : b.subs with _ | ⟨x, xs⟩
  · exact absurd hb h
  · simp [LSet.merge, hb]

theorem sameDecls_self (f : Found) : f.sameDecls f = true := by
  unfold Found.sameDecls
  cases h : f.kind <;> simp [List.all_eq_true]

theorem merge_self (isBase : Access.Sub → Access.Sub → Bool) (s : LSet) : s.merge isBase s = s := by
  have hu : s.subs ++ s.subs.filter (fun x => !s.subs.contains x) = s.subs := by
    have : s.subs.filter (fun x => !s.subs.contains x) = [] := by
      rw [List.filter_eq_nil_iff]
      intro x hx
      simp [hx]
    rw [this, List.append_nil]
  unfold LSet.merge
  simp only [hu]
  by_cases h1 : (s.subs.isEmpty || s.subs.all fun x => s.subs.any fun y => isBase x y) = true
  · simp only [h1, ↓reduceIte]
  · simp only [h1, ↓reduceIte, Bool.false_eq_true]
    cases s with
    | mk d subs =>
      cases d with
      | none => rfl
      | some f => simp [sameDecls_self]

theorem under_nonvirtual (b : ClassId) (k : Nat) (p : List Nat) :
    Access.Sub.under false b k { path := p } = { path := k :: p } := rfl

theorem isBaseSub_nonvirtual (v : Access.View) (d : ClassId) (x y : List Nat) :
    v.isBaseSub d { path := x } { path := y } = (x != y && y.isPrefixOf x) := by
  by_cases h : x = y
  · subst h; simp [Access.View.isBaseSub]
  · have : ({ path := x } : Access.Sub) ≠ { path := y } := by
      intro e; cases e; exact h rfl
    have h1 : (({ path := x } : Access.Sub) != { path := y }) = true := bne_iff_ne.mpr this
    have h2 : (x != y) = true := bne_iff_ne.mpr h
    simp [Access.View.isBaseSub, h1, h2]

/-- Without virtual base-specifiers, the subobject a path of base-specifiers reaches is that path. -/
theorem subOf_go_nonvirtual (v : Access.View) (hv : ∀ x, v.virtualBases x = []) (b : ClassId) :
    ∀ (fuel : Nat) (d : ClassId) (p : List Nat) (q : List Nat), p ∈ v.paths fuel d b →
      Access.View.subOf.go v d p { path := q } = { path := q ++ p }
  | 0, _, _, _, h => by simp [Access.View.paths] at h
  | fuel + 1, d, p, q, h => by
    simp only [Access.View.paths, List.mem_append, List.mem_flatMap, List.mem_map] at h
    rcases h with h | ⟨⟨⟨x, a⟩, k⟩, hm, p', hp', rfl⟩
    · split at h
      · simp at h; subst h; simp [Access.View.subOf.go]
      · simp at h
    · have hk := List.mk_mem_zipIdx_iff_getElem?.mp hm
      simp only [Access.View.subOf.go, hk, Access.View.isVirtual, hv, List.contains_nil, Bool.false_eq_true,
        ↓reduceIte]
      rw [subOf_go_nonvirtual v hv b fuel x p' (q ++ [k]) hp']
      simp

theorem subOf_nonvirtual (v : Access.View) (hv : ∀ x, v.virtualBases x = []) (d b : ClassId) (p : List Nat)
    (h : p ∈ v.paths 1000 d b) : v.subOf d p = { path := p } := by
  have := subOf_go_nonvirtual v hv b 1000 d p [] h
  simpa [Access.View.subOf] using this

theorem lookupSet_own (s : Read → Log) (bases : Access.View) (find : ClassId → Q (Option Found))
    (fuel : Nat) (x : ClassId) (f : Found) (h : run s (find x) = some f) :
    run s (lookupSet bases find (fuel + 1) x) = { decls := some f, subs := [{}] } := by
  simp only [lookupSet]
  rw [run_bind, h]
  rfl

/-- The nearest-first search: the first class on the chain of single bases whose search finds the
name. -/
def nearestDecl (s : Read → Log) (bases : Access.View) (find : ClassId → Q (Option Found)) :
    Nat → ClassId → Option Found
  | 0, _ => none
  | fuel + 1, x =>
    match run s (find x) with
    | some f => some f
    | none => match bases.bases x with
      | [(b, _)] => nearestDecl s bases find fuel b
      | _ => none

/-- A lookup set of at most one subobject. -/
def Single (r : LSet) : Prop := r = {} ∨ ∃ f p, r = { decls := some f, subs := [p] }

theorem lookupSet_chain (s : Read → Log) (bases : Access.View) (find : ClassId → Q (Option Found))
    (hb : ∀ x, (bases.bases x).length ≤ 1) :
    ∀ (fuel : Nat) (x : ClassId), Single (run s (lookupSet bases find fuel x)) ∧
      (run s (lookupSet bases find fuel x)).decls = nearestDecl s bases find fuel x
  | 0, _ => by
    simp only [lookupSet, nearestDecl, run_pure]
    exact ⟨Or.inl rfl, by first | rfl | trivial⟩
  | fuel + 1, x => by
    simp only [lookupSet, nearestDecl]
    rw [run_bind]
    cases hx : run s (find x) with
    | some f => exact ⟨.inr ⟨f, {}, rfl⟩, rfl⟩
    | none =>
      simp only
      have hlen := hb x
      cases hbx : bases.bases x with
      | nil =>
        simp only [List.map_nil, List.zipIdx_nil, mergeBases, run_pure]
        exact ⟨Or.inl rfl, by first | rfl | trivial⟩
      | cons b rest =>
        cases rest with
        | cons _ _ => rw [hbx] at hlen; simp at hlen
        | nil =>
          obtain ⟨b, _⟩ := b
          simp only [List.map_cons, List.map_nil, List.zipIdx_cons, List.zipIdx_nil, mergeBases]
          rw [run_bind, run_pure]
          obtain ⟨hs, hd⟩ := lookupSet_chain s bases find hb fuel b
          rcases hs with he | ⟨g, p, he⟩
          · rw [he] at hd ⊢
            refine ⟨.inl ?_, ?_⟩
            · simp [LSet.merge, LSet.under]
            · simp [LSet.merge, LSet.under] at hd ⊢
              exact hd
          · rw [he] at hd ⊢
            have hne : (({ decls := some g, subs := [p] } : LSet).under (bases.isVirtual x 0) b 0).subs ≠ [] := by
              simp [LSet.under]
            rw [empty_merge _ _ hne]
            exact ⟨.inr ⟨g, Access.Sub.under (bases.isVirtual x 0) b 0 p, rfl⟩, hd⟩

end MemberLookupProps
