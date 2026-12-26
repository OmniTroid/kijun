import Formal.Lookup
import Cxx.Sema.Elab
import Cxx.Syntax.Parser
/-! Semantic analysis binds names to the declarations the parser's lookup found, and asks
completeness of the log (MODEL.md 14; `Cxx/Sema/Elab.lean`, `Cxx/Sema/Lookup.lean`).

- `declOf_head`, `memberSet_head`: the declaration a search finds is the first of the lookup set
  it records (`Found.decls`), so the set the parser hands to semantic analysis starts with the
  declaration `classify` answered.
- `refOf_decls`: the syntax tree records exactly that set (`Parse.refOf`).
- `bound_some`: the entity semantic analysis binds a name to is the entity of one of those
  declarations; `bound_bind`: and the entity of a declaration is the one bound to its event.
- `classComplete_iff`: a class is complete at the point analysis has reached exactly when the
  log has its `complete` event before that point; `isComplete_mono`: once complete, it stays
  complete at every later point of every longer log (MODEL.md 2.1, monotone);
  `isComplete_reuse`: the answer is unchanged by events that do not complete that class.
- `records_checked`, `candidates_defined_in_set`, `candidates_complete`: a member function's record,
  bound at its point of declaration, is what the complete class says of it once the check at the
  closing brace passes; a call in the definition of a class has as candidates records whose events
  are in the lookup set, and a call of a member function of a complete class has the candidates it
  had before (S21).
- `classifyQ_starts`, `lookupMember_bound`: the member lookups semantic analysis asks at its point
  (`Lookup.classifyAt`, `Elab.Env.lookupMember`) answer a lookup set that starts with the member
  found, in the class it was found in, and the member class member access binds is the entity of
  a declaration of that set; `candidates_in_set`: a member call's candidates are member functions
  whose declarations are in the set.
- `inNs_starts`, `bound_flags`: a qualified name of a namespace member (`N::x`, `::x`) is bound as an
  unqualified one is: its lookup set, from the search of the namespace's scope, starts with the
  declaration found, and binding reads only the set (S24).
- `classifyAt_reuse`, `clsAt_reuse`: those lookups, and the base classes the access rules' view
  reads (`Lookup.viewAt`), are reusable as the parser's classifications are (`classify_reuse`). -/
namespace BindingProps
open Cxx Cxx.Lookup Cxx.Query

/-- The declaration a search in a scope finds is the first of its lookup set. -/
theorem declOf_head (evs : Log) (t : Want) (f : Found) (h : declOf evs t = some f) :
    f.decls.head? = f.id := by
  unfold declOf at h
  simp only at h
  generalize List.filterMap _ evs = ds at h
  cases ds with
  | nil => simp at h
  | cons x rest =>
    obtain ⟨i, k⟩ := x
    simp only [Option.some.injEq] at h
    subst h
    simp

/-- In a class, the member found is the first of the lookup set. -/
theorem memberSet_head (m : Member) (ms : List Member) : (memberSet (m :: ms)).head? = some m.id := by
  simp [memberSet]

/-- The syntax tree records the lookup set as the parser's lookup found it. -/
theorem refOf_decls (f : Found) : (Parse.refOf f).decls = f.decls.map (·.val) := rfl

/-- A name is bound only to the entity of a declaration its lookup found. -/
theorem bound_some (env : Elab.Env) (r : Ref) (v : Elab.VarInfo) (h : env.bound r = some v) :
    ∃ i ∈ r.decls, ∃ w, env.entity i = some w ∧ v.var = w.var ∧ v.ty = w.ty ∧ v.owner = w.owner := by
  unfold Elab.Env.bound at h
  cases hf : r.decls.findSome? env.entity with
  | none => simp [hf] at h
  | some w =>
    rw [hf] at h
    obtain ⟨i, hi, hw⟩ := List.exists_of_findSome?_eq_some hf
    refine ⟨i, hi, w, hw, ?_⟩
    simp only [Option.map_some, Option.some.injEq] at h
    subst h
    split <;> (try split) <;> simp

/-- The entity of a declaration is the one last bound to its event. -/
theorem entity_bind (env : Elab.Env) (i : Nat) (v : Elab.VarInfo) : (env.bind (some i) v).entity i = some v := by
  simp [Elab.Env.bind, Elab.Env.entity]

/-- So a name whose lookup found that declaration, outside a class, denotes that entity. -/
theorem bound_bind (env : Elab.Env) (i : Nat) (v : Elab.VarInfo) :
    (env.bind (some i) v).bound { decls := [i] } = some v := by
  simp [Elab.Env.bound, entity_bind]

/-! ### Completeness from the log -/

theorem matches_complete (c : ClassId) (e : Event) : (Read.complete c).matches e = true ↔ e = .complete c := by
  cases e <;> simp [Read.matches]
  exact eq_comm

/-- A class is complete at point `p` of the log exactly when its `complete` event precedes `p`. -/
theorem isComplete_iff (log : Log) (p : Nat) (c : ClassId) :
    isComplete log p c = true ↔ ∃ i : EventId, i.val < p ∧ (i, Event.complete c) ∈ log := by
  have h : isComplete log p c =
      !(((log.filter (·.1.val < p)).filter fun q => (Read.complete c).matches q.2).isEmpty) := rfl
  rw [h]
  constructor
  · intro hne
    cases hl : ((log.filter (·.1.val < p)).filter fun q => (Read.complete c).matches q.2) with
    | nil => rw [hl] at hne; simp at hne
    | cons q rest =>
      have hq : q ∈ ((log.filter (·.1.val < p)).filter fun q => (Read.complete c).matches q.2) := by
        rw [hl]; simp
      rw [List.mem_filter, List.mem_filter] at hq
      obtain ⟨⟨hm, hp⟩, he⟩ := hq
      have he' := (matches_complete c q.2).mp he
      refine ⟨q.1, by simpa using hp, ?_⟩
      rw [← he']
      exact hm
  · rintro ⟨i, hi, hm⟩
    have hq : (i, Event.complete c) ∈ ((log.filter (·.1.val < p)).filter fun q => (Read.complete c).matches q.2) := by
      rw [List.mem_filter, List.mem_filter]
      exact ⟨⟨hm, by simpa using hi⟩, (matches_complete c _).mpr rfl⟩
    cases hl : ((log.filter (·.1.val < p)).filter fun q => (Read.complete c).matches q.2) with
    | nil => rw [hl] at hq; simp at hq
    | cons _ _ => simp

/-- The point analysis has reached decides it: `Env.cls?` answers from the log. -/
theorem classComplete_iff (env : Elab.Env) (c : ClassId) :
    env.classComplete c = true ↔ ∃ i : EventId, i.val < env.point ∧ (i, Event.complete c) ∈ env.log :=
  isComplete_iff _ _ _

/-- What analysis recorded of a class is used only where the log says it is complete. -/
theorem cls_complete (env : Elab.Env) (c : ClassId) (ci : Elab.ClassInfo) (h : env.cls? c = some ci) :
    env.classComplete c = true := by
  unfold Elab.Env.cls? at h
  split at h
  · assumption
  · contradiction

/-- Completeness is monotone: complete at a point of a log, a class is complete at every later
point of the log extended by later events. -/
theorem isComplete_mono (log ext : Log) (p p' : Nat) (c : ClassId) (hp : p ≤ p') (h : isComplete log p c = true) :
    isComplete (ext ++ log) p' c = true := by
  rw [isComplete_iff] at *
  obtain ⟨i, hi, hm⟩ := h
  exact ⟨i, Nat.lt_of_lt_of_le hi hp, List.mem_append_right _ hm⟩

/-- Tracked reuse (MODEL.md 5): appending events none of which completes the class leaves the
answer unchanged. -/
theorem isComplete_reuse (log ext : Log) (p : Nat) (c : ClassId) (h : ∀ q ∈ ext, q.2 ≠ .complete c) :
    isComplete (ext ++ log) p c = isComplete log p c := by
  apply Bool.eq_iff_iff.mpr
  rw [isComplete_iff, isComplete_iff]
  constructor
  · rintro ⟨i, hi, hm⟩
    rcases List.mem_append.mp hm with hm | hm
    · exact absurd rfl (h _ hm)
    · exact ⟨i, hi, hm⟩
  · rintro ⟨i, hi, hm⟩
    exact ⟨i, hi, List.mem_append_right _ hm⟩

/-! ### Member lookups at the point semantic analysis has reached -/

theorem run_bind {R V α β : Type} (s : R → V) (q : Query R V α) (f : α → Query R V β) :
    run s (q >>= f) = run s (f (run s q)) := by
  induction q with
  | ret a => rfl
  | read r k ih => exact ih (s r)

theorem run_pure {R V α : Type} (s : R → V) (a : α) : run s (pure a : Query R V α) = a := rfl

/-- The lookup set a search in one class records starts with the member it found. -/
def Starts (f : Found) : Prop := f.decls.head? = f.id

theorem readOwnSet_head (s : Read → Log) (x : ClassId) (n : String) (m : Member) (ds : List EventId)
    (h : run s (readOwnSet x n) = some (m, ds)) : ds.head? = some m.id := by
  unfold readOwnSet at h
  rw [run_bind] at h
  simp only [ask, run] at h
  generalize membersOf (s (.member x n)) = ms at h
  rw [run_pure] at h
  cases ms with
  | nil => simp at h
  | cons m' rest =>
    simp only [List.head?_cons, Option.map_some, Option.some.injEq, Prod.mk.injEq] at h
    obtain ⟨rfl, rfl⟩ := h
    exact memberSet_head _ _

theorem toList_head {α : Type} (o : Option α) : o.toList.head? = o := by cases o <;> rfl

/-- [class.member.lookup]/5: merging lookup sets keeps a declaration set one of theirs, so it still
starts with the declaration a search found. -/
theorem merge_starts (isBase : Access.Sub → Access.Sub → Bool) (a b : LSet) (ha : ∀ f, a.decls = some f → Starts f)
    (hb : ∀ f, b.decls = some f → Starts f) :
    ∀ f, (a.merge isBase b).decls = some f → Starts f := by
  intro f h
  unfold LSet.merge at h
  split at h
  · exact ha f h
  · split at h
    · exact hb f h
    · split at h
      · rename_i f1 g1 h1 _
        split at h
        · cases h; exact ha f1 h1
        · cases h
      · cases h

theorem mergeBases_starts (s : Read → Log) (sub : ClassId → Q LSet) (v : Access.View) (c : ClassId)
    (hsub : ∀ x f, (run s (sub x)).decls = some f → Starts f) :
    ∀ (bs : List (ClassId × Nat)) (acc : LSet), (∀ f, acc.decls = some f → Starts f) →
      ∀ f, (run s (mergeBases sub v c bs acc)).decls = some f → Starts f
  | [], acc, h => by
    intro f hf
    simp only [mergeBases, run_pure] at hf
    exact h f hf
  | (b, k) :: bs, acc, h => by
    intro f hf
    simp only [mergeBases] at hf
    rw [run_bind] at hf
    exact mergeBases_starts s sub v c hsub bs _
      (merge_starts _ _ ((run s (sub b)).under (v.isVirtual c k) b k) h (fun g hg => hsub b g hg)) f hf

/-- The lookup set of a name in a class ([class.member.lookup]/3, /4) has a declaration set that
starts with the declaration the search in the scope of the class that declares it found. -/
theorem lookupSet_starts (s : Read → Log) (bases : Access.View) (find : ClassId → Q (Option Found))
    (hf : ∀ x a, run s (find x) = some a → Starts a) :
    ∀ (fuel : Nat) (x : ClassId) (f : Found), (run s (lookupSet bases find fuel x)).decls = some f → Starts f
  | 0, _, f, h => by simp [lookupSet, run_pure] at h
  | fuel + 1, x, f, h => by
    simp only [lookupSet] at h
    rw [run_bind] at h
    cases hx : run s (find x) with
    | some a =>
      rw [hx] at h
      simp only [run_pure, Option.some.injEq] at h
      subst h
      exact hf x a hx
    | none =>
      rw [hx] at h
      exact mergeBases_starts s _ bases x (fun y g hg => lookupSet_starts s bases find hf fuel y g hg) _ {}
        (fun g hg => by cases hg) f h

/-- The result of the search (/6), an invalid declaration set included, which has none. -/
theorem result_starts (r : LSet) (c : ClassId) (h : ∀ f, r.decls = some f → Starts f) :
    Starts ((r.result c).getD {}) := by
  unfold LSet.result
  split
  · rfl
  · split
    · rename_i g hg
      exact h g hg
    · rfl

/-- The search `.member c` and `.own c` answer: a member found in some class starts its lookup
set. -/
theorem classifyQ_starts (s : Read → Log) (cx : QCtx) (n : String) (c : ClassId)
    (hl : cx.lookup = .member c ∨ cx.lookup = .own c) :
    (run s (classifyQ cx n)).decl.isSome = true → Starts (run s (classifyQ cx n)) := by
  rcases hl with hl | hl
  · simp only [classifyQ, hl]
    rw [run_bind, run_bind, run_pure]
    intro _
    apply result_starts
    apply lookupSet_starts
    intro x a ha
    rw [run_bind] at ha
    cases ho : run s (readOwnSet x n) with
    | some p =>
      obtain ⟨m, ds⟩ := p
      rw [ho] at ha
      simp only [run_pure, Option.some.injEq] at ha
      subst ha
      exact readOwnSet_head s x n m ds ho
    | none =>
      rw [ho] at ha
      simp only at ha
      split at ha
      · simp only [run_pure, Option.some.injEq] at ha
        subst ha
        exact toList_head _
      · simp [run_pure] at ha
  · simp only [classifyQ, hl]
    rw [run_bind]
    cases ho : run s (readOwnSet c n) with
    | some p =>
      obtain ⟨m, ds⟩ := p
      simp only [run_pure]
      intro _
      exact readOwnSet_head s c n m ds ho
    | none =>
      simp only
      rw [run_bind]
      split
      · simp only [run_pure]; intro _; exact toList_head _
      · simp [run_pure]

theorem classifyAt_starts (log : Log) (p : Nat) (acc : List ClassId) (l : Lookup) (n : String) (c : ClassId)
    (hl : l = .member c ∨ l = .own c) (h : (classifyAt log p acc l n).decl.isSome = true) :
    Starts (classifyAt log p acc l n) :=
  classifyQ_starts _ { scopes := [], access := acc, any := false, lookup := l } n c hl h

/-- Class member access binds the name to what the query answered (MODEL.md 14): the lookup set
starts with the declaration the query found, in the class `decl` it found it in, and the entity the
name denotes is the entity of a declaration of that set. -/
theorem lookupMember_bound (env : Elab.Env) (c : ClassId) (n : String) (mf : Elab.MemberFound)
    (h : env.lookupMember c n = some mf) :
    mf.found.decl = some mf.decl ∧ Starts mf.found ∧
    ∀ v, mf.ent = some v → ∃ i ∈ mf.found.decls, ∃ w, env.entity i.val = some w ∧ v.var = w.var ∧ v.ty = w.ty ∧
      v.owner = w.owner := by
  unfold Elab.Env.lookupMember at h
  simp only at h
  generalize hf : (if (classifyAt env.log env.point env.access (.own c) n).decl.isSome = true then
      classifyAt env.log env.point env.access (.own c) n
    else classifyAt env.log env.point env.access (.member c) n) = f at h
  cases hd : f.decl with
  | none => rw [hd] at h; simp at h
  | some x =>
    rw [hd] at h
    simp only [Option.map_some, Option.some.injEq] at h
    subst h
    refine ⟨hd, ?_, ?_⟩
    · have hs : f.decl.isSome = true := by rw [hd]; rfl
      split at hf
      · subst hf; exact classifyAt_starts _ _ _ _ n c (.inr rfl) hs
      · subst hf; exact classifyAt_starts _ _ _ _ n c (.inl rfl) hs
    · intro v hv
      obtain ⟨i, hi, w, hw, h1, h2, h3⟩ := bound_some env _ v hv
      obtain ⟨j, hj, rfl⟩ := List.mem_map.mp hi
      exact ⟨j, hj, w, hw, h1, h2, h3⟩

/-- The candidates of a member call are the member functions whose declarations the lookup set
holds ([over.match.funcs.general]/1): each has its event among them. -/
theorem candidates_in_set (ms : List Elab.MethodInfo) (set : List Nat) :
    ∀ m ∈ ms.filter (fun m => m.id.any set.contains), ∃ i, m.id = some i ∧ i ∈ set := by
  intro m hm
  rw [List.mem_filter] at hm
  obtain ⟨-, h⟩ := hm
  cases hid : m.id with
  | none => rw [hid] at h; simp at h
  | some i => rw [hid] at h; exact ⟨i, rfl, by simpa using h⟩

/-- Tracked reuse of the lookups semantic analysis asks (MODEL.md 5): `classify_reuse` covers them.
At a later point, whose log up to it is the earlier one with events `ext` appended, none of which
answers a read the earlier lookup made, the answer is the same. -/
theorem classifyAt_reuse (log log' : Log) (p p' : Nat) (acc : List ClassId) (l : Lookup) (n : String) (ext : Log)
    (hlog : upTo log' p' = ext ++ upTo log p)
    (hnone : ∀ q ∈ ext, ∀ r ∈ (classifyAtTraced log p acc l n).2, r.matches q.2 = false) :
    classifyAt log' p' acc l n = classifyAt log p acc l n :=
  LookupProps.classify_reuse { st := State.at log p acc, lookup := l } { st := State.at log' p' acc, lookup := l } n ext
    hlog rfl hnone

/-- And the view the access rules ask about (`Elab.Env.view`): the base class the log gives at a
point is unchanged by later events that do not answer the read `.cls c`. -/
theorem clsAt_reuse (log log' : Log) (p p' : Nat) (c : ClassId) (ext : Log)
    (hlog : upTo log' p' = ext ++ upTo log p) (hnone : ∀ q ∈ ext, (Read.cls c).matches q.2 = false) :
    clsAt log' p' c = clsAt log p c := by
  unfold clsAt readCls
  simp only [run_bind, ask, run, run_pure]
  rw [hlog, LookupProps.answer_append ext _ _ hnone]

/-- The member lookups of class member access, `C::m` and `&C::m` (`Elab.Env.memberLookup`), also in
a class being defined, answer what `lookupMember` answers at the point, or stop
([class.member.lookup]/6): so `lookupMember_bound` holds of what they bind, whether the class is
complete or being defined (nothing in it asks for completeness). -/
theorem memberLookup_found (env : Elab.Env) (c : ClassId) (n : String) (mf : Elab.MemberFound)
    (h : env.memberLookup c n = .ok (some mf)) : env.lookupMember c n = some mf := by
  unfold Elab.Env.memberLookup at h
  simp only at h
  split at h
  · cases h
  · split at h
    · cases h
    · exact Except.ok.inj h

theorem memberLookup_bound (env : Elab.Env) (c : ClassId) (n : String) (mf : Elab.MemberFound)
    (h : env.memberLookup c n = .ok (some mf)) :
    mf.found.decl = some mf.decl ∧ Starts mf.found ∧
    ∀ v, mf.ent = some v → ∃ i ∈ mf.found.decls, ∃ w, env.entity i.val = some w ∧ v.var = w.var ∧ v.ty = w.ty ∧
      v.owner = w.owner :=
  lookupMember_bound env c n mf (memberLookup_found env c n mf h)

/-- A member has one entity from its declaration on (MODEL.md 14): the entities bound to the events
of a class's members, each data member's at its point of declaration, pass the check at the closing
brace (`Elab.Env.boundAre`) only if each is exactly the one `classEntities` gives from the complete
class. -/
theorem entities_checked (env : Elab.Env) (es : List (Nat × Elab.VarInfo)) (h : env.boundAre es = true) :
    ∀ p ∈ es, env.entity p.1 = some p.2 := by
  intro p hp
  unfold Elab.Env.boundAre at h
  have := List.all_eq_true.mp h p hp
  simpa using this

/-- The index a data member's entity carries is the one it was bound with: its position among the
subobjects of its class (`Elab.dataEntity`, `Elab.anonEntity`). -/
theorem dataEntity_field (cls : ClassId) (m : MemberDecl) (k : Nat) (w : Option Nat) :
    (Elab.dataEntity cls m k w).field = some (k, none) := rfl

theorem anonEntity_field (cls : ClassId) (am : MemberDecl) (k : Nat) (u : ClassId) (um : Elab.MemberInfo)
    (j : Nat) : (Elab.anonEntity cls am k u um j).field = some (k, some j) ∧
      (Elab.anonEntity cls am k u um j).anonOf = some (u, j) := ⟨rfl, rfl⟩

/-- A member function has one record from its declaration on (MODEL.md 14, S21): the records bound to
the events of a class's member functions at their points of declaration (`Elab.Env.declareMethod`)
pass the check at the closing brace (`Elab.Env.recordsAre`) only if each is exactly what the complete
class says of the function, but for whether it is pure or `final`, which the closing brace decides. -/
theorem records_checked (env : Elab.Env) (ms : List Elab.MethodInfo) (h : env.recordsAre ms = true) :
    ∀ m ∈ ms, ∀ i, m.id = some i → env.recs.lookup i = some { m with pure := false, final := false } := by
  intro m hm i hi
  unfold Elab.Env.recordsAre at h
  have := List.all_eq_true.mp h m hm
  simpa [hi] using this

/-- The candidates of a call of a member function of a class being defined are records bound at
their points of declaration whose events are in the lookup set ([over.match.funcs.general]/1,
[class.member.lookup]/3). -/
theorem candidates_defined_in_set (env : Elab.Env) (c : ClassId) (set : List Nat) (ms : List Elab.MethodInfo)
    (hc : env.cls? c = none) (h : env.candidates c set = some ms) :
    ∀ m ∈ ms, ∃ i, i ∈ set ∧ (i, m) ∈ env.recs := by
  intro m hm
  unfold Elab.Env.candidates at h
  rw [hc] at h
  simp only at h
  split at h
  · simp only [Option.some.injEq] at h
    subst h
    rw [List.mem_map] at hm
    obtain ⟨⟨i, r⟩, hp, rfl⟩ := hm
    rw [List.mem_filter] at hp
    obtain ⟨hp, hs⟩ := hp
    exact ⟨i, by simpa using hs, List.mem_reverse.mp hp⟩
  · simp at h

/-- For a complete class the candidates are what they were before S21: its member functions, as the
complete class says of them, whose declarations are in the lookup set; so `candidates_in_set` holds
of them. -/
theorem candidates_complete (env : Elab.Env) (c : ClassId) (ci : Elab.ClassInfo) (set : List Nat)
    (hc : env.cls? c = some ci) :
    env.candidates c set = some (ci.methods.filter fun m => m.id.any set.contains) := by
  unfold Elab.Env.candidates
  rw [hc]

/-! ### Namespaces (S24) -/

/-- The declaration qualified lookup in a namespace finds is the first of the lookup set it records. -/
theorem inNs_starts (st : State) (s : ScopeId) (p : Bool) (n : String) :
    (classify { st := st, lookup := .inNs s p } n).decls.head? = (classify { st := st, lookup := .inNs s p } n).id := by
  simp only [classify, Ctx.qctx, classifyQ, ask, bind, Query.bind, pure, run]
  cases h : declOf (st.answer (.names s n)) (if p then .nested else .all) with
  | none => rfl
  | some f => exact declOf_head _ _ f h

/-- Binding reads only the lookup set: whether the name was qualified or parenthesized, and the point
argument-dependent lookup searches from, do not change the entity a name is bound to. -/
theorem bound_flags (env : Elab.Env) (r : Ref) (q pa : Bool) (pt : Nat) :
    env.bound { r with qualified := q, paren := pa, point := pt } = env.bound r := rfl

end BindingProps
