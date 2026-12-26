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
  extends the other's, and the subobject a path reaches is that path.
- (S27) `membersOf_none`, `homeOf_none`, `readOwnSet_none`: with no member using-declarator among the
  events a class search reads, the members it finds are the class's own, as before S27, and the home of
  the lookup set is the class alone, every access the declared one; `membersOf_using_only` and
  `membersOf_using`: a member using-declarator contributes only the declaration it names
  ([basic.lookup.general]/3), never itself.
- (S28) `hide_sub`, `hide_removed`, `hide_none`: [namespace.udecl]/11's hiding (`Elab.Env.hide`) only
  removes declarations, each a member function a using-declarator of a class where the set was found
  names that corresponds, as a member of that class, to one of the class's member functions in the set;
  with no member using-declarator naming a member function it removes nothing, so the lookup sets and the
  candidates are S27's.
- (S31) `keptMembers_sub`: [basic.lookup.general]/4 in a class scope only discards members; with members of one
  kind it discards none and the lookup set and its home are S30's (`Formal/Lookup.lean`,
  `memberSet_same`, `homeOf_same`), and so is the member found (`memberOf_same`). `keptMembers_one_kind`: the lookup set never
  holds both a type and a non-type. `wantedMembers_types`, `kept_types`: a type-only search considers, and
  so finds, only types. -/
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
      | some f =>
        have hh : f.homes.filter (fun x => !decide (x ∈ f.homes)) = [] := by
          rw [List.filter_eq_nil_iff]
          intro x hx
          simp [hx]
        simp [sameDecls_self, hh]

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

/-! ### Member using-declarators (S27) -/

/-- The events a class search reads hold no member using-declarator. -/
def NoMemberUsing (evs : Log) : Prop := ∀ p ∈ evs, ∀ c a n k t, p.2 ≠ .memberUsing c a n k t

/-- The members a class search finds in a log without member using-declarators are its `member` events,
as before S27. -/
theorem membersOf_none (evs : Log) (h : NoMemberUsing evs) :
    membersOf evs = evs.filterMap fun p => match p.2 with
      | .member _ a n k => some { name := n, kind := k, access := a, id := p.1 }
      | _ => none := by
  unfold membersOf
  induction evs with
  | nil => rfl
  | cons p ps ih =>
    have hp := h p (List.mem_cons_self ..)
    have ih := ih (fun q hq => h q (List.mem_cons_of_mem _ hq))
    simp only [List.filterMap_cons, ih]
    cases hq : p.2 with
    | memberUsing c a n k t => exact absurd hq (hp c a n k t)
    | _ => rfl

/-- And none of them comes through a using-declarator. -/
theorem membersOf_none_viaUsing (evs : Log) (h : NoMemberUsing evs) : ∀ m ∈ membersOf evs, m.viaUsing = false := by
  rw [membersOf_none evs h]
  intro m hm
  obtain ⟨p, -, hp⟩ := List.mem_filterMap.mp hm
  split at hp
  · simp only [Option.some.injEq] at hp; rw [← hp]
  · simp at hp

/-- [basic.lookup.general]/4 only discards members: those it keeps are among the members. -/
theorem keptMembers_sub (ms : List Member) : ∀ m ∈ keptMembers ms, m ∈ ms := by
  intro m hm
  unfold keptMembers at hm
  split at hm
  · exact (List.mem_filter.mp hm).1
  · exact hm

/-- The home of members none of which comes through a using-declarator is their class alone. -/
theorem homeOf_none (x : ClassId) (ms : List Member) (h : ∀ m ∈ ms, m.viaUsing = false) : homeOf x ms = (x, []) := by
  unfold homeOf
  simp only [Prod.mk.injEq, true_and]
  rw [List.filterMap_eq_nil_iff]
  intro y hy
  have := h y (keptMembers_sub ms y hy)
  simp [this]

/-- So the class search's lookup set in one class is found there with its declared accesses. -/
theorem readOwnSet_none (s : Read → Log) (x : ClassId) (n : String) (t : Bool) (h : NoMemberUsing (s (.member x n)))
    (m : Member) (ds : List EventId) (hh : Home) (al : List (EventId × Lookup.Kind))
    (ho : run s (readOwnSet x n t) = some (m, ds, hh, al)) : hh = (x, []) := by
  unfold readOwnSet at ho
  rw [run_bind] at ho
  simp only [ask, run, run_pure] at ho
  have hv := membersOf_none_viaUsing _ h
  have hw : ∀ m ∈ wantedMembers (s (.member x n)) t, m.viaUsing = false := by
    intro m hm
    unfold wantedMembers at hm
    split at hm
    · exact hv m (List.mem_filter.mp hm).1
    · exact hv m hm
  generalize wantedMembers (s (.member x n)) t = ms at ho hw
  cases hk : (keptMembers ms).head? with
  | none => rw [hk] at ho; simp at ho
  | some m' =>
    rw [hk] at ho
    simp only [Option.map_some, Option.some.injEq, Prod.mk.injEq] at ho
    obtain ⟨-, -, rfl, -⟩ := ho
    exact homeOf_none x _ hw

/-- A member using-declarator's event contributes, as a member, the declaration it names, with the
access of its member-declaration, and marked as coming through a using-declarator
([basic.lookup.general]/3: the search replaces it; [class.access.general]/4). -/
theorem membersOf_using (evs : Log) (p : EventId × Event) (hp : p ∈ evs) (c : ClassId) (a : Access) (n : String)
    (k : Lookup.Kind) (t : EventId) (he : p.2 = .memberUsing c a n k t) :
    { name := n, kind := k, access := a, id := t, viaUsing := true } ∈ membersOf evs := by
  unfold membersOf
  apply List.mem_filterMap.mpr
  exact ⟨p, hp, by rw [he]⟩

/-- Every member that comes through a using-declarator is the declaration a member using-declarator
event names, never that event itself. -/
theorem membersOf_using_only (evs : Log) (m : Member) (hm : m ∈ membersOf evs) (hu : m.viaUsing = true) :
    ∃ p ∈ evs, ∃ c, p.2 = .memberUsing c m.access m.name m.kind m.id := by
  unfold membersOf at hm
  obtain ⟨p, hp, he⟩ := List.mem_filterMap.mp hm
  revert he
  cases hq : p.2 with
  | member c a n k =>
    simp only [Option.some.injEq]
    intro he; subst he; simp at hu
  | memberUsing c a n k t =>
    simp only [Option.some.injEq]
    intro he; subst he
    exact ⟨p, hp, c, hq⟩
  | _ => simp

/-! ### Member using-declarators naming member functions (S28) -/

/-- [namespace.udecl]/11's hiding only removes declarations. -/
theorem hide_sub (env : Elab.Env) (hs : List (ClassId × List (Nat × Access))) (ds : List Nat) :
    ∀ i ∈ env.hide hs ds, i ∈ ds := by
  intro i hi
  unfold Elab.Env.hide at hi
  exact (List.mem_filter.mp hi).1

/-- With no member using-declarator of the lookup set's homes naming a member function, nothing is
hidden: the sets, and so the candidates, are S27's. -/
theorem hide_none (env : Elab.Env) (hs : List (ClassId × List (Nat × Access))) (ds : List Nat)
    (h : ∀ x us, (x, us) ∈ hs → ∀ p ∈ us, env.methodOf p.1 = none) : env.hide hs ds = ds := by
  unfold Elab.Env.hide
  apply List.filter_eq_self.mpr
  intro i _
  simp only [Bool.not_eq_true']
  apply List.any_eq_false.mpr
  intro ⟨x, us⟩ hxu
  simp only [Bool.and_eq_true, not_and]
  intro hu
  obtain ⟨p, hp, hpi⟩ := List.any_eq_true.mp hu
  have hpi : p.1 = i := by simpa using hpi
  rw [← hpi, h x us hxu p hp]
  simp

/-- A declaration the hiding leaves out is a member function a using-declarator of a home class `x`
names, which corresponds, as a member of `x`, to a member function of `x` in the set: only base
member functions hidden by /11 are removed. -/
theorem hide_removed (env : Elab.Env) (hs : List (ClassId × List (Nat × Access))) (ds : List Nat) (i : Nat)
    (hi : i ∈ ds) (hn : i ∉ env.hide hs ds) :
    ∃ x us, (x, us) ∈ hs ∧ (∃ p ∈ us, p.1 = i) ∧ ∃ b, (env.methodOf i).map (·.2) = some b ∧
      ∃ j ∈ ds, ∃ m, env.methodOf j = some (x, m) ∧ Elab.correspondsIn x b m = true := by
  unfold Elab.Env.hide at hn
  rw [List.mem_filter] at hn
  simp only [hi, true_and, Bool.not_eq_true', Bool.not_eq_false] at hn
  obtain ⟨⟨x, us⟩, hxu, hh⟩ := List.any_eq_true.mp hn
  simp only [Bool.and_eq_true] at hh
  obtain ⟨hu, hm⟩ := hh
  obtain ⟨p, hp, hpi⟩ := List.any_eq_true.mp hu
  refine ⟨x, us, hxu, ⟨p, hp, by simpa using hpi⟩, ?_⟩
  cases hb : env.methodOf i with
  | none => rw [hb] at hm; simp at hm
  | some ob =>
    rw [hb] at hm
    simp only at hm
    obtain ⟨j, hj, hjm⟩ := List.any_eq_true.mp hm
    cases hmj : env.methodOf j with
    | none => rw [hmj] at hjm; simp at hjm
    | some om =>
      rw [hmj] at hjm
      simp only [Bool.and_eq_true, beq_iff_eq] at hjm
      obtain ⟨hx, hc⟩ := hjm
      refine ⟨ob.2, rfl, j, hj, om.2, ?_, hc⟩
      rw [hmj, ← hx]

/-! ### A class or an enumeration beside other declarations of its name (S31) -/

/-- The lookup set in a class scope never holds both a type and a non-type ([basic.lookup.general]/4). -/
theorem keptMembers_one_kind (ms : List Member) : LookupProps.OneKind (keptMembers ms) := by
  intro a ha b hb
  unfold keptMembers at ha hb
  by_cases hn : (ms.any fun x => !x.kind.isType) = true
  · simp only [hn, ↓reduceIte] at ha hb
    simp only [List.mem_filter, Bool.not_eq_true'] at ha hb
    rw [ha.2, hb.2]
  · simp only [hn, Bool.false_eq_true, ↓reduceIte] at ha hb
    simp only [List.any_eq_true, Bool.not_eq_true', not_exists, not_and, Bool.not_eq_false] at hn
    rw [hn a ha, hn b hb]

/-- A type-only search considers only the members that are types ([basic.lookup.general]/4). -/
theorem wantedMembers_types (evs : Log) : ∀ m ∈ wantedMembers evs true, m.kind.isType = true := by
  intro m hm
  simp only [wantedMembers, ite_true, List.mem_filter] at hm
  exact hm.2

/-- So what it finds, the lookup set, holds only types. -/
theorem kept_types (evs : Log) : ∀ m ∈ keptMembers (wantedMembers evs true), m.kind.isType = true :=
  fun m hm => wantedMembers_types evs m (keptMembers_sub _ m hm)

/-- And the member a search finds is the latest of its lookup set, which with members of one kind is the
latest member, S30's. -/
theorem memberOf_same (evs : Log) (h : LookupProps.OneKind (membersOf evs)) : memberOf evs = (membersOf evs).head? := by
  unfold memberOf
  rw [LookupProps.keptMembers_same _ h]

end MemberLookupProps
