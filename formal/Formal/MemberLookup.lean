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
  ([basic.lookup.general]/3), never itself; (S32) once however many using-declarators name it (`onceEach_sub`,
  `onceEach_none`, `onceEach_keeps`).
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

/-- (S32) Each declaration once (`onceEach`) only leaves members out. -/
theorem onceEach_sub : ∀ (seen : List EventId) (l : List Member), ∀ m ∈ onceEach seen l, m ∈ l := by
  intro seen l
  induction l generalizing seen with
  | nil => intro m hm; simp [onceEach] at hm
  | cons x xs ih =>
    intro m hm
    unfold onceEach at hm
    split at hm
    · exact List.mem_cons_of_mem _ (ih _ m hm)
    · cases hm with
      | head => exact List.mem_cons_self ..
      | tail _ h => exact List.mem_cons_of_mem _ (ih _ m h)

/-- And none of the members that do not come through a using-declarator. -/
theorem onceEach_none : ∀ (seen : List EventId) (l : List Member), (∀ m ∈ l, m.viaUsing = false) →
    onceEach seen l = l := by
  intro seen l
  induction l generalizing seen with
  | nil => intro; rfl
  | cons x xs ih =>
    intro h
    have hx := h x (List.mem_cons_self ..)
    unfold onceEach
    simp only [hx, Bool.false_and, Bool.false_eq_true, ite_false]
    rw [ih _ (fun m hm => h m (List.mem_cons_of_mem _ hm))]

/-- A declaration a using-declarator names is kept, unless an earlier member gave it (`seen`). -/
theorem onceEach_keeps : ∀ (seen : List EventId) (l : List Member) (m : Member), m ∈ l → m.viaUsing = true →
    m.id ∈ seen ∨ ∃ m' ∈ onceEach seen l, m'.id = m.id ∧ m'.viaUsing = true := by
  intro seen l
  induction l generalizing seen with
  | nil => intro m hm; simp at hm
  | cons x xs ih =>
    intro m hm hu
    by_cases hc : (x.viaUsing && seen.contains x.id) = true
    · have he : onceEach seen (x :: xs) = onceEach seen xs := by simp only [onceEach, hc, ite_true]
      rw [he]
      rcases List.mem_cons.mp hm with hx | hx
      · subst hx
        exact Or.inl (List.elem_iff.mp (Bool.and_eq_true _ _ |>.mp hc).2)
      · exact ih seen m hx hu
    · have he : onceEach seen (x :: xs) = x :: onceEach (if x.viaUsing then x.id :: seen else seen) xs := by
        simp only [onceEach, hc, Bool.false_eq_true, ite_false]
      rw [he]
      rcases List.mem_cons.mp hm with hx | hx
      · subst hx
        exact Or.inr ⟨m, List.mem_cons_self .., rfl, hu⟩
      · rcases ih (if x.viaUsing then x.id :: seen else seen) m hx hu with hs | ⟨m', hm', hq, hv⟩
        · by_cases hv : x.viaUsing = true
          · simp only [hv, ↓reduceIte] at hs
            rcases List.mem_cons.mp hs with hs | hs
            · exact Or.inr ⟨x, List.mem_cons_self .., hs.symm, hv⟩
            · exact Or.inl hs
          · simp only [hv, Bool.false_eq_true, ↓reduceIte] at hs
            exact Or.inl hs
        · exact Or.inr ⟨m', List.mem_cons_of_mem _ hm', hq, hv⟩

/-- The members a class search finds in a log without member using-declarators are its `member` events,
as before S27. -/
theorem membersOf_none (evs : Log) (h : NoMemberUsing evs) :
    membersOf evs = evs.filterMap fun p => match p.2 with
      | .member _ a n k => some { name := n, kind := k, access := a, id := p.1 }
      | _ => none := by
  unfold membersOf
  rw [onceEach_none]
  rotate_left
  · intro m hm
    obtain ⟨p, hp, he⟩ := List.mem_filterMap.mp hm
    revert he
    cases hq : p.2 with
    | member c a n k => simp only [Option.some.injEq]; intro he; rw [← he]
    | memberUsing c a n k t => exact absurd hq (h p hp c a n k t)
    | _ => simp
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

/-- A member using-declarator's event contributes, as a member, the declaration it names, marked as coming
through a using-declarator ([basic.lookup.general]/3: the search replaces it; [class.access.general]/4),
once however many using-declarators name it (S32: `onceEach`; with the access of the latest). -/
theorem membersOf_using (evs : Log) (p : EventId × Event) (hp : p ∈ evs) (c : ClassId) (a : Access) (n : String)
    (k : Lookup.Kind) (t : EventId) (he : p.2 = .memberUsing c a n k t) :
    ∃ m ∈ membersOf evs, m.id = t ∧ m.viaUsing = true := by
  unfold membersOf
  have hm : ({ name := n, kind := k, access := a, id := t, viaUsing := true } : Member) ∈
      evs.filterMap (fun p => match p.2 with
        | .member _ a n k => some { name := n, kind := k, access := a, id := p.1 }
        | .memberUsing _ a n k t => some { name := n, kind := k, access := a, id := t, viaUsing := true }
        | _ => none) := List.mem_filterMap.mpr ⟨p, hp, by rw [he]⟩
  rcases onceEach_keeps [] _ _ hm rfl with h | h
  · simp at h
  · exact h

/-- Every member that comes through a using-declarator is the declaration a member using-declarator
event names, never that event itself. -/
theorem membersOf_using_only (evs : Log) (m : Member) (hm : m ∈ membersOf evs) (hu : m.viaUsing = true) :
    ∃ p ∈ evs, ∃ c, p.2 = .memberUsing c m.access m.name m.kind m.id := by
  unfold membersOf at hm
  obtain ⟨p, hp, he⟩ := List.mem_filterMap.mp (onceEach_sub _ _ m hm)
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

/-! ### [namespace.udecl]/8 after /11's hiding (S32) -/

/-- The check rejects nothing when no two using-declarators of the class name one declaration and none
names one of `seen`. -/
theorem checkUsingDuplicates_disjoint (env : Elab.Env) (d : ClassDef) :
    ∀ (us : List MemberUsing) (seen : List Nat), (∀ u ∈ us, ∀ i ∈ u.named, i ∉ seen) →
      us.Pairwise (fun a b => ∀ i ∈ a.named, i ∉ b.named) → Elab.checkUsingDuplicates env d us seen = .ok () := by
  intro us
  induction us with
  | nil => intro _ _ _; rfl
  | cons u us ih =>
    intro seen h hp
    have hn : ((u.named.filter fun i => (env.methodOf i).isSome && !Elab.usingHidden env d i).any
        fun i => seen.contains i) = false := by
      rw [List.any_eq_false]
      intro i hi hs
      exact h u (List.mem_cons_self ..) i (List.mem_filter.mp hi).1 (List.elem_iff.mp hs)
    unfold Elab.checkUsingDuplicates
    simp only [hn, Bool.false_eq_true, ite_false]
    apply ih
    · intro u' hu' i hi hs
      rcases List.mem_append.mp hs with hs | hs
      · exact h u' (List.mem_cons_of_mem _ hu') i hi hs
      · exact (List.rel_of_pairwise_cons hp hu') i (List.mem_filter.mp hs).1 hi
    · exact hp.of_cons

/-- A member function /11 hides is never reported: without the functions /11 hides from every
using-declarator of the class, the check answers the same. -/
theorem checkUsingDuplicates_hidden (env : Elab.Env) (d : ClassDef) :
    ∀ (us : List MemberUsing) (seen : List Nat),
      Elab.checkUsingDuplicates env d (us.map fun u => { u with named := u.named.filter (!Elab.usingHidden env d ·) }) seen =
      Elab.checkUsingDuplicates env d us seen := by
  intro us
  induction us with
  | nil => intro; rfl
  | cons u us ih =>
    intro seen
    have hf : ((u.named.filter (!Elab.usingHidden env d ·)).filter fun i => (env.methodOf i).isSome && !Elab.usingHidden env d i) =
        u.named.filter fun i => (env.methodOf i).isSome && !Elab.usingHidden env d i := by
      rw [List.filter_filter]
      apply List.filter_congr
      intro i _
      cases (env.methodOf i).isSome <;> cases Elab.usingHidden env d i <;> rfl
    simp only [List.map_cons, Elab.checkUsingDuplicates, hf, ih]

/-- So a program none of whose member functions named by two using-declarators of a class escapes /11's
hiding passes the check: every one of them is hidden, and without them the sets are disjoint. -/
theorem checkUsingDuplicates_all_hidden (env : Elab.Env) (d : ClassDef) (us : List MemberUsing)
    (h : (us.map fun u => { u with named := u.named.filter (!Elab.usingHidden env d ·) }).Pairwise
      (fun a b => ∀ i ∈ a.named, i ∉ b.named)) :
    Elab.checkUsingDuplicates env d us [] = .ok () := by
  rw [← checkUsingDuplicates_hidden]
  exact checkUsingDuplicates_disjoint env d _ [] (fun _ _ _ _ h => by simp at h) h

end MemberLookupProps
