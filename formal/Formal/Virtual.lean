import Cxx.Sema.Elab
import Cxx.Eval.Machine
import Formal.Binding
/-! Virtual functions: the table of final overriders of a class and the steps of construction that
record the dynamic type (MODEL.md 14; `overriderTable`, `groupSubs`, `resolveEntry`, `liftSub`,
`withDynamic` in `Cxx/Sema/Elab.lean`).

The table (S17) groups the entries of the direct base classes' tables by function and subobject
(`groupSubs`; a shared virtual base class subobject has one entry, from as many candidates as direct base
classes have it) and resolves each group (`resolveEntry`, [class.virtual]/2).

- `overriderTable_base`: every entry of a base class subobject's table (each base's entries, their
  subobjects lifted to the class's canonical paths, `elabClass`) has an entry in the class's table with
  the same function and subobject, so a virtual call of it through any base class subobject of an object
  whose dynamic type is the class finds a final overrider for that subobject ([class.virtual]/2,
  [expr.call]/2).
- `overriderTable_own`: each virtual function the class declares is an entry, its own final overrider
  there ("any virtual function overrides itself").
- `overriderTable_overCls`: each entry's final overrider is a function of the class or the final
  overrider of an entry of a base class's table, so one of the class or of one of its base classes (by
  induction on the lattice of base classes, `overriderTable_chain`).
- `overriderTable_nonvirtual`, `overriderConflicts_nonvirtual`: when no two entries of the base classes'
  tables are for the same function and subobject, as without virtual base classes (`prefixed_nodup`:
  each base's entries prefixed with the index of its base-specifier, `liftSub_nonvirtual`), the table is
  the one of S14 and S15 (`overriderTableNV`), so virtual dispatch there is unchanged, and the ill-formed
  case of [class.virtual]/2 does not arise (`nonvirtual_table`).
- `withDynamic_last`, `withDynamic_noBase`: in the initializations a constructor of a dynamic class
  (polymorphic, or with a virtual base class) makes, for a most derived object or a base class
  subobject, the step right before those of its members records the constructor's class as the dynamic
  type in every record of the object, its virtual base class subobjects' included ([class.cdtor]/4),
  after the initializations of the base class subobjects.
- `recordSub_within`, `recordSub_self` (S20): a virtual call finds the subobject it is for in the
  recorded class's object as before S20 wherever the record holds the class called on or a class derived
  from it, the cases S17 handled (`recordSub` in `Cxx/Eval/Machine.lean`); only a record shared with a
  base class whose destructor set it takes the new case.
- `baseVirtualsAt_later`, `declareMethod_later` (S28): a member function's record, whether it is virtual
  included, is the same however far analysis's point has moved past its point of declaration, the base
  classes being complete there; the only thing a member using-declarator does to the environment the
  records are built in is to move that point (`EntitiesProps.pastUsings_point`), and the table of final
  overriders is built from the records and the bases' tables, so it is the table of the class without its
  member using-declarators: a using-declaration declares no member function and overrides nothing
  ([class.virtual]/2). -/
namespace VirtualProps
open Cxx Cxx.Elab

/-- The key of an entry: its function and its subobject. -/
def key (v : Virtual) : Lookup.FunId × List Nat := (v.fn, v.sub)

theorem same_iff (x v : Virtual) : (x.fn == v.fn && x.sub == v.sub) = true ↔ key x = key v := by
  simp [key, Prod.ext_iff]

theorem groupSubsN_nodup : ∀ (l : List Virtual) (n : Nat), l.length ≤ n → (l.map key).Nodup →
    groupSubsN n l = l.map fun v => (v, [v])
  | [], n, _, _ => by cases n <;> simp [groupSubsN]
  | v :: vs, n, hn, hd => by
    cases n with
    | zero => simp at hn
    | succ m =>
      simp only [List.map_cons, List.nodup_cons, List.mem_map] at hd
      have h1 : vs.filter (fun x => x.fn == v.fn && x.sub == v.sub) = [] := by
        rw [List.filter_eq_nil_iff]
        intro x hx hs
        exact hd.1 ⟨x, hx, (same_iff x v).mp hs⟩
      have h2 : vs.filter (fun x => !(x.fn == v.fn && x.sub == v.sub)) = vs := by
        rw [List.filter_eq_self]
        intro x hx
        cases h : (x.fn == v.fn && x.sub == v.sub)
        · rfl
        · exact absurd ⟨x, hx, (same_iff x v).mp h⟩ hd.1
      simp only [groupSubsN, h1, h2, List.map_cons]
      rw [groupSubsN_nodup vs m (by simp at hn; omega) hd.2]
theorem finalOverriders_single (below : List Nat → List Nat → Bool) (v : Virtual) :
    finalOverriders below [v] = [v] := by
  simp [finalOverriders]

theorem resolveEntry_single (over : Virtual → Option Virtual) (below : List Nat → List Nat → Bool) (v : Virtual) :
    resolveEntry over below (v, [v]) = match over v with
      | some m => { v with over := m.over, overCls := m.overCls, overRet := m.overRet, overPure := m.overPure }
      | none => v := by
  unfold resolveEntry
  cases over v with
  | some m => rfl
  | none => simp only [finalOverriders_single]

theorem groupSubsN_mem : ∀ (l : List Virtual) (n : Nat) (g : Virtual × List Virtual), g ∈ groupSubsN n l →
    g.1 ∈ l ∧ ∀ c ∈ g.2, c ∈ l
  | [], n, g, h => by cases n <;> simp [groupSubsN] at h
  | v :: vs, 0, g, h => by simp [groupSubsN] at h
  | v :: vs, m + 1, g, h => by
    simp only [groupSubsN, List.mem_cons] at h
    rcases h with rfl | h
    · refine ⟨List.mem_cons_self .., fun c hc => ?_⟩
      simp only [List.mem_cons, List.mem_filter] at hc
      rcases hc with rfl | ⟨hc, _⟩
      · exact List.mem_cons_self ..
      · exact List.mem_cons_of_mem _ hc
    · obtain ⟨h1, h2⟩ := groupSubsN_mem _ m g h
      exact ⟨List.mem_cons_of_mem _ ((List.mem_filter.mp h1).1),
        fun c hc => List.mem_cons_of_mem _ ((List.mem_filter.mp (h2 c hc)).1)⟩

theorem groupSubsN_cover : ∀ (l : List Virtual) (n : Nat), l.length ≤ n → ∀ x ∈ l,
    ∃ g ∈ groupSubsN n l, key g.1 = key x
  | [], _, _, x, hx => by simp at hx
  | v :: vs, 0, hn, _, _ => by simp at hn
  | v :: vs, m + 1, hn, x, hx => by
    simp only [groupSubsN, List.mem_cons, exists_eq_or_imp]
    by_cases h : (x.fn == v.fn && x.sub == v.sub) = true
    · exact Or.inl ((same_iff x v).mp h).symm
    · right
      have hx' : x ∈ vs.filter (fun x => !(x.fn == v.fn && x.sub == v.sub)) := by
        rcases List.mem_cons.mp hx with rfl | hx
        · simp at h
        · exact List.mem_filter.mpr ⟨hx, by cases hh : (x.fn == v.fn && x.sub == v.sub) <;> simp_all⟩
      have hl : (vs.filter (fun x => !(x.fn == v.fn && x.sub == v.sub))).length ≤ m :=
        Nat.le_trans (List.length_filter_le _ _) (by simp at hn; omega)
      exact groupSubsN_cover _ m hl x hx'

theorem finalOverriders_sub (below : List Nat → List Nat → Bool) (cands : List Virtual) :
    ∀ c ∈ finalOverriders below cands, c ∈ cands := by
  intro c hc
  unfold finalOverriders at hc
  have hds : ∀ (acc : List Virtual), (∀ x ∈ acc, x ∈ cands) → ∀ (rest : List Virtual), (∀ x ∈ rest, x ∈ cands) →
      ∀ x ∈ rest.foldl (fun acc c => if acc.any (fun x => x.over == c.over && x.this == c.this) then acc else acc ++ [c]) acc,
        x ∈ cands := by
    intro acc hacc rest
    induction rest generalizing acc with
    | nil => intro _ x hx; exact hacc x hx
    | cons r rs ih =>
      intro hr x hx
      simp only [List.foldl_cons] at hx
      refine ih _ ?_ (fun y hy => hr y (List.mem_cons_of_mem _ hy)) x hx
      split
      · exact hacc
      · intro y hy
        rcases List.mem_append.mp hy with hy | hy
        · exact hacc y hy
        · simp at hy; rw [hy]; exact hr r (List.mem_cons_self ..)
  exact hds [] (by simp) cands (fun x hx => hx) c (List.mem_filter.mp hc).1

theorem resolveEntry_from (over : Virtual → Option Virtual) (below : List Nat → List Nat → Bool)
    (g : Virtual × List Virtual) :
    (resolveEntry over below g).fn = g.1.fn ∧ (resolveEntry over below g).cls = g.1.cls ∧
      (resolveEntry over below g).sub = g.1.sub ∧
      ((∃ m, over g.1 = some m ∧ (resolveEntry over below g).overCls = m.overCls) ∨
        (resolveEntry over below g).overCls = g.1.overCls ∨
        ∃ c ∈ g.2, (resolveEntry over below g).overCls = c.overCls) := by
  unfold resolveEntry
  cases hm : over g.1 with
  | some m => exact ⟨rfl, rfl, rfl, Or.inl ⟨m, rfl, rfl⟩⟩
  | none =>
    simp only
    split
    · next c hc =>
      exact ⟨rfl, rfl, rfl, Or.inr (Or.inr ⟨c, finalOverriders_sub below g.2 c (by rw [hc]; simp), rfl⟩)⟩
    · exact ⟨rfl, rfl, rfl, Or.inr (Or.inl rfl)⟩
def overriderTableNV (base own : List Virtual) (over : Virtual → Option Virtual) : List Virtual :=
  base.map (fun v => match over v with
    | some m => { v with over := m.over, overCls := m.overCls, overRet := m.overRet, overPure := m.overPure }
    | none => v) ++ own

theorem overriderTable_nonvirtual (base own : List Virtual) (over : Virtual → Option Virtual)
    (below : List Nat → List Nat → Bool) (h : (base.map key).Nodup) :
    overriderTable base own over below = overriderTableNV base own over := by
  unfold overriderTable groupSubs overriderTableNV
  rw [groupSubsN_nodup base base.length (Nat.le_refl _) h, List.map_map]
  congr 1
  apply List.map_congr_left
  intro v _
  exact resolveEntry_single over below v

theorem overriderConflicts_nonvirtual (base : List Virtual) (over : Virtual → Option Virtual)
    (below : List Nat → List Nat → Bool) (h : (base.map key).Nodup) : overriderConflicts base over below = [] := by
  unfold overriderConflicts groupSubs
  rw [groupSubsN_nodup base base.length (Nat.le_refl _) h]
  simp [finalOverriders_single]

theorem overriderTable_base (base own : List Virtual) (over : Virtual → Option Virtual)
    (below : List Nat → List Nat → Bool) (v : Virtual) (h : v ∈ base) :
    ∃ e ∈ overriderTable base own over below, e.fn = v.fn ∧ e.sub = v.sub := by
  obtain ⟨g, hg, hk⟩ := groupSubsN_cover base base.length (Nat.le_refl _) v h
  refine ⟨resolveEntry over below g, List.mem_append_left _ (List.mem_map_of_mem hg), ?_⟩
  have hr := resolveEntry_from over below g
  simp only [key, Prod.mk.injEq] at hk
  exact ⟨hr.1.trans hk.1, hr.2.2.1.trans hk.2⟩

theorem overriderTable_overCls (base own : List Virtual) (over : Virtual → Option Virtual)
    (below : List Nat → List Nat → Bool) (c : Lookup.ClassId)
    (hown : ∀ o ∈ own, o.overCls = c) (hover : ∀ v m, over v = some m → m ∈ own)
    (e : Virtual) (he : e ∈ overriderTable base own over below) :
    e.overCls = c ∨ ∃ v ∈ base, e.overCls = v.overCls := by
  unfold overriderTable at he
  rcases List.mem_append.mp he with h | h
  · obtain ⟨g, hg, rfl⟩ := List.mem_map.mp h
    obtain ⟨h1, h2⟩ := groupSubsN_mem base base.length g hg
    rcases (resolveEntry_from over below g).2.2.2 with ⟨m, hm, hc⟩ | hc | ⟨x, hx, hc⟩
    · exact Or.inl (hc.trans (hown m (hover _ m hm)))
    · exact Or.inr ⟨g.1, h1, hc⟩
    · exact Or.inr ⟨x, h2 x hx, hc⟩
  · exact Or.inl (hown e h)
theorem liftSub_nonvirtual (mlen : Nat) (vbases : List Lookup.ClassId) (bl : ClassLayout) (k : Nat) (p : List Nat)
    (hp : ∀ j ∈ p.head?, j < bl.members.length) : liftSub mlen vbases bl k false p = k :: p := by
  unfold liftSub
  cases p with
  | nil => rfl
  | cons j rest =>
    simp only [List.head?_cons, Option.mem_def, Option.some.injEq, forall_eq'] at hp
    simp [Nat.not_le.mpr hp]

def prefixed (ts : List (List Virtual)) (start : Nat) : List Virtual :=
  (ts.zipIdx start).flatMap fun (t, k) => t.map fun v => { v with sub := k :: v.sub }

theorem prefixed_head (ts : List (List Virtual)) (start : Nat) :
    ∀ v ∈ prefixed ts start, ∃ k rest, v.sub = k :: rest ∧ start ≤ k := by
  induction ts generalizing start with
  | nil => simp [prefixed]
  | cons t ts ih =>
    intro v hv
    simp only [prefixed, List.zipIdx_cons, List.flatMap_cons, List.mem_append] at hv
    rcases hv with hv | hv
    · obtain ⟨w, _, rfl⟩ := List.mem_map.mp hv
      exact ⟨start, w.sub, rfl, Nat.le_refl _⟩
    · obtain ⟨k, rest, h1, h2⟩ := ih (start + 1) v hv
      exact ⟨k, rest, h1, by omega⟩

theorem prefixed_nodup (ts : List (List Virtual)) (h : ∀ t ∈ ts, (t.map key).Nodup) (start : Nat) :
    ((prefixed ts start).map key).Nodup := by
  induction ts generalizing start with
  | nil => simp [prefixed]
  | cons t ts ih =>
    have hrest := ih (fun t' ht' => h t' (List.mem_cons_of_mem _ ht')) (start + 1)
    have ht := h t (List.mem_cons_self ..)
    simp only [prefixed, List.zipIdx_cons, List.flatMap_cons, List.map_append] at hrest ⊢
    refine List.nodup_append.mpr ⟨?_, hrest, ?_⟩
    · rw [List.map_map]
      have : (key ∘ fun v : Virtual => { v with sub := start :: v.sub }) = (fun p => (p.1, start :: p.2)) ∘ key := by
        funext v; rfl
      rw [this, ← List.map_map]
      exact List.Pairwise.map _ (fun a b hne heq => hne (by
        obtain ⟨a1, a2⟩ := a; obtain ⟨b1, b2⟩ := b
        simp only [Prod.mk.injEq, List.cons.injEq, true_and] at heq
        simp [heq])) ht
    · intro a ha b hb hab
      obtain ⟨v, hv, rfl⟩ := List.mem_map.mp ha
      obtain ⟨u, _, rfl⟩ := List.mem_map.mp hv
      obtain ⟨w, hw, rfl⟩ := List.mem_map.mp hb
      obtain ⟨k, rest, h1, h2⟩ := prefixed_head ts (start + 1) w hw
      have h2' := congrArg Prod.snd hab
      simp only [key, h1, List.cons.injEq] at h2'
      omega

theorem overriderTable_own (base own : List Virtual) (over : Virtual → Option Virtual)
    (below : List Nat → List Nat → Bool) (o : Virtual) (h : o ∈ own) (self : o.over = o.fn) :
    ∃ e ∈ overriderTable base own over below, e.fn = o.fn ∧ e.over = o.fn :=
  ⟨o, List.mem_append_right _ h, rfl, self⟩

/-- If every entry of the base class subobjects' tables has its final overrider in one of a set of
classes (the base classes and their own base classes), every entry of the class's table has it in
the class or in that set. -/
theorem overriderTable_chain (base own : List Virtual) (over : Virtual → Option Virtual)
    (below : List Nat → List Nat → Bool) (c : Lookup.ClassId)
    (chain : List Lookup.ClassId) (hbase : ∀ v ∈ base, v.overCls ∈ chain)
    (hown : ∀ o ∈ own, o.overCls = c) (hover : ∀ v m, over v = some m → m ∈ own)
    (e : Virtual) (he : e ∈ overriderTable base own over below) : e.overCls ∈ c :: chain := by
  rcases overriderTable_overCls base own over below c hown hover e he with h | ⟨v, hv, h⟩
  · simp [h]
  · simp [h, hbase v hv]

/-- The table the class's closing brace makes: `over` finds the overrider among the class's own. -/
theorem find_mem (own : List Virtual) (v m : Virtual) (h : own.find? (·.overrides v) = some m) : m ∈ own :=
  List.mem_of_find?_eq_some h

/-- Without virtual base classes: the bases' tables, each without two entries for one function and
subobject, prefixed with the indices of their base-specifiers, give the table of S14 and S15 and no
function with two final overriders. -/
theorem nonvirtual_table (ts : List (List Virtual)) (h : ∀ t ∈ ts, (t.map key).Nodup) (own : List Virtual)
    (over : Virtual → Option Virtual) (below : List Nat → List Nat → Bool) :
    overriderTable (prefixed ts 0) own over below = overriderTableNV (prefixed ts 0) own over ∧
      overriderConflicts (prefixed ts 0) over below = [] :=
  ⟨overriderTable_nonvirtual _ own over below (prefixed_nodup ts h 0),
   overriderConflicts_nonvirtual _ over below (prefixed_nodup ts h 0)⟩

theorem withDynamic_last (ci : ClassInfo) (path : List Nat) (parts : List (List (List Nat × TExpr)))
    (vparts : Option (List (List Nat × TExpr))) (dyn : ci.layout.dynamic = true) (hb : ci.bases ≠ []) :
    ∃ pre, withDynamic ci path parts vparts =
      pre ++ (path, .setDynamic ci.id .constructed (ci.owners ++ ci.vowners)) :: (parts.drop ci.bases.length).flatten := by
  unfold withDynamic
  have hb' : ci.bases.isEmpty = false := by cases h : ci.bases <;> simp_all
  simp only [dyn, hb', Bool.not_true, Bool.false_eq_true, ↓reduceIte]
  exact ⟨[(path, .setDynamic ci.id .started (if vparts.isSome then ci.owners ++ ci.vowners else ci.owners))] ++
    vparts.getD [] ++ (parts.take ci.bases.length).flatten, by simp⟩

theorem withDynamic_noBase (ci : ClassInfo) (path : List Nat) (parts : List (List (List Nat × TExpr)))
    (vparts : Option (List (List Nat × TExpr))) (dyn : ci.layout.dynamic = true) (hb : ci.bases = []) :
    withDynamic ci path parts vparts =
      (path, .setDynamic ci.id .constructed (ci.owners ++ ci.vowners)) :: vparts.getD [] ++ parts.flatten := by
  unfold withDynamic
  simp [dyn, hb]

/-- S20: where the record's path `q` from the recorded class's object ends with the path `r` from the
subobject called on to its record, the record holding the subobject's class or a class derived from it,
the subobject is the one S17's computation gave: `q` without `r`. -/
theorem recordSub_within (q r : List Nat) (h : q.drop (q.length - r.length) = r) :
    Eval.recordSub q r = some (.inl (q.take (q.length - r.length))) := by
  simp [Eval.recordSub, h]

/-- S20: a record that holds the class called on itself, whose path from that object is the subobject's
own path to its record: the subobject is the recorded object. -/
theorem recordSub_self (r : List Nat) : Eval.recordSub r r = some (.inl []) := by
  simp [Eval.recordSub]

/-! ### Member using-declarators (S28)

A using-declaration declares no member function ([class.virtual]/2, [namespace.udecl]/1), so it overrides
nothing: the table of final overriders a class's closing brace builds (`overriderTable`) takes the class's
own member functions' records (`Env.declareMethod`) and its direct bases' tables, and a member
using-declarator is neither. What a member using-declarator does to the environment `elabClass` builds the
records in is to move analysis's point past its events (`Env.pastUsings`, `EntitiesProps.pastUsings_point`);
`declareMethod_later` shows that the record of a member function, whether it is virtual included, is the same
however far the point has moved, the base classes being complete at the class-head. So the table of a class
is that of the class without its member using-declarators. -/

theorem flatMap_congr' {α β : Type} {f g : α → List β} : ∀ {l : List α}, (∀ x ∈ l, f x = g x) → l.flatMap f = l.flatMap g
  | [], _ => rfl
  | a :: l, h => by
    simp only [List.flatMap_cons, h a (List.mem_cons_self ..), flatMap_congr' (fun x hx => h x (List.mem_cons_of_mem _ hx))]

/-- The bases' tables a record is decided from are the same at any later point, the bases being complete
at the earlier one. -/
theorem baseVirtualsAt_later (log : Lookup.Log) (q p : Nat) (hp : q ≤ p) (classes : List ClassInfo) (d : ClassDef)
    (hb : ∀ x ∈ d.bases, Lookup.isComplete log q x.1 = true) :
    baseVirtualsAt log p classes d = baseVirtualsAt log q classes d := by
  unfold baseVirtualsAt
  apply flatMap_congr'
  intro x hx
  have h1 := hb x hx
  have h2 := BindingProps.isComplete_mono log [] q p x.1 hp h1
  simp only [List.nil_append] at h2
  simp only [h1, h2]

/-- The record `Env.declareMethod` binds for a member function, and its function and entity, do not
depend on how far analysis's point has moved past its point, the direct base classes being complete there
([class.derived.general]/2). -/
theorem declareMethod_later (env : Env) (p : Nat) (hp : env.point ≤ p) (d : ClassDef) (m : MethodDef)
    (hb : ∀ x ∈ d.bases, env.classComplete x.1 = true) :
    (({ env with point := p } : Env).declareMethod d m).1.recs = (env.declareMethod d m).1.recs ∧
    (({ env with point := p } : Env).declareMethod d m).2 = (env.declareMethod d m).2 ∧
    (({ env with point := p } : Env).declareMethod d m).1.decls = (env.declareMethod d m).1.decls := by
  have hv := baseVirtualsAt_later env.log env.point p hp env.classes d hb
  unfold Env.declareMethod Env.declareFun
  cases hi : m.id with
  | none => simp
  | some i =>
    simp only [Env.bind, Env.past]
    split
    · simp
    · split
      · simp
      · simp only [hv]
        exact ⟨trivial, trivial, trivial⟩

end VirtualProps
