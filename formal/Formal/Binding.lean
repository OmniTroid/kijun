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
- `records_checked`: a member function's record, bound at its point of declaration, is what the
  complete class says of it once the check at the closing brace passes (S21).
- `classifyQ_starts`, `lookupMember_bound`: the member lookups semantic analysis asks at its point
  (`Lookup.classifyAt`, `Elab.Env.lookupMember`) answer a lookup set that starts with the member
  found, in the class it was found in, and the member class member access binds is the entity of
  a declaration of that set, after [namespace.udecl]/11's hiding, which keeps the class found and the
  set's first declaration first and only removes declarations (`hideFound_decl`, `hideFound_starts`,
  `hideFound_sub`; S28); `candidates_in_set`: a member call's candidates are member functions whose
  declarations are in the set, each the record the class that declares it holds for its event, what
  the complete class says of it or the record bound at its point of declaration in a class being
  defined (S21), so one a member using-declarator names is its own record with its own `FunId`
  (S28, MODEL.md 3).
- `inNs_starts`, `bound_flags`: a qualified name of a namespace member (`N::x`, `::x`) is bound as an
  unqualified one is: its lookup set, from the searches of the namespace's scope, of its inline
  namespace set and of the namespaces using-directives nominate (`unite_starts`, `searchAll_starts`,
  `qualNs_starts`), starts with the declaration found, and binding reads only the set (S24, S25).
- `alias_nsOf`: a namespace alias designates its namespace wherever a namespace-name is looked up, and
  is one entity with it (S25).
- `notAmbiguous_single`: a lookup set found by several searches that semantic analysis does not call
  ambiguous and that has a declaration of a variable, an enumerator or a parameter has only that one
  ([basic.lookup.general]/1), or (S26) declarations that all denote that entity, so the name is bound to
  it (S25).
- (S26) `declOf_decls_origin`, `declOf_using_found`: a name found by a search is bound to declarations of
  the scope or to those its using-declarators name, never to a using-declarator, so to the entity of a
  declaration a using-declarator names; `notAmbiguous_single` with one entity found twice.
- `classifyAt_reuse`, `clsAt_reuse`: those lookups, and the base classes the access rules' view
  reads (`Lookup.viewAt`), are reusable as the parser's classifications are (`classify_reuse`).
- (S30) `assignCands_none`: without a using-declarator naming `operator=` in the class, the candidates of
  an assignment are S29's, the class's own assignment operators; `assignCands_in_set`: every candidate is
  one of the class's own or one its using-declarators name; `namedAssigns_from_base`: [namespace.udecl]/11
  only removes, each operator a using-declarator names being one the search in its base class finds and
  corresponding to none of the class's own; `checkAssignUsings_ok`, `namedCands_mem`: once checked, they are
  the named ones with the using-declarator's access; `checkAssignUsings_none`: no using-declarator, none.
- (S35) `bound_without_using`: without a member using-declarator among a name's homes the binding is S34's;
  `bound_via_using`: an enumerator that is no class member, found in a class through one, is named as found in
  that class, so access control applies to the using-declarator ([class.access.general]/4). -/
namespace BindingProps
open Cxx Cxx.Lookup Cxx.Query

/-- The declaration a search in a scope finds is the first of its lookup set. -/
theorem declOf_head (evs : Log) (t : Want) (r : Bool) (f : Found) (h : declOf evs t r = some f) :
    f.decls.head? = f.id := by
  unfold declOf at h
  simp only at h
  split at h
  · rename_i i k tail heq
    simp only [Option.some.injEq] at h
    subst h
    simp only
    rw [heq]
    rfl
  · simp at h

/-- In a class, the member found, the first that [basic.lookup.general]/4 keeps, is the first of the
lookup set. -/
theorem memberSet_head (m : Member) (ms : List Member) (h : (keptMembers ms).head? = some m) :
    (memberSet ms).head? = some m.id := by
  simp [memberSet, List.head?_map, h]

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

theorem readOwnSet_head (s : Read → Log) (x : ClassId) (n : String) (t : Bool) (m : Member) (ds : List EventId)
    (hh : Home) (al : List (EventId × Lookup.Kind))
    (h : run s (readOwnSet x n t) = some (m, ds, hh, al)) : ds.head? = some m.id := by
  unfold readOwnSet at h
  rw [run_bind] at h
  simp only [ask, run] at h
  generalize wantedMembers (s (.member x n)) t = ms at h
  rw [run_pure] at h
  cases hk : (keptMembers ms).head? with
  | none => rw [hk] at h; simp at h
  | some m' =>
    rw [hk] at h
    simp only [Option.map_some, Option.some.injEq, Prod.mk.injEq] at h
    obtain ⟨rfl, rfl, -, -⟩ := h
    exact memberSet_head _ _ hk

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
  · simp only [classifyQ, hl, classifyQ.memberQ]
    rw [run_bind, run_bind, run_pure]
    intro _
    apply result_starts
    apply lookupSet_starts
    intro x a ha
    rw [run_bind] at ha
    cases ho : run s (readOwnSet x n false) with
    | some p =>
      obtain ⟨m, ds, hh, al⟩ := p
      rw [ho] at ha
      simp only [run_pure, Option.some.injEq] at ha
      subst ha
      exact readOwnSet_head s x n false m ds hh al ho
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
      obtain ⟨m, ds, hh, al⟩ := p
      simp only [run_pure]
      intro _
      exact readOwnSet_head s c n false m ds hh al ho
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

/-- (S28) The hiding of [namespace.udecl]/11 keeps where the lookup set was found and its first declaration
first (`Starts`), and only removes declarations. -/
theorem hideFound_decl (env : Elab.Env) (f : Found) : (env.hideFound f).decl = f.decl := by
  unfold Elab.Env.hideFound; dsimp only; split <;> rfl

theorem hideFound_starts (env : Elab.Env) (f : Found) (h : Starts f) : Starts (env.hideFound f) := by
  unfold Elab.Env.hideFound; dsimp only; split
  · exact h
  · rfl

theorem hideFound_sub (env : Elab.Env) (f : Found) : ∀ i ∈ (env.hideFound f).decls, i ∈ f.decls := by
  intro i hi
  unfold Elab.Env.hideFound at hi
  dsimp only at hi
  split at hi
  · exact hi
  · exact (List.mem_filter.mp hi).1

/-- Class member access binds the name to what the query answered (MODEL.md 14): the lookup set
starts with the declaration the query found in some class, the entity the name denotes is the entity
of a declaration of that set, and the class `decl` of the member is the one that entity says declares
it, also when the search found it through a member using-declarator of another class (S27); the set is
the query's after [namespace.udecl]/11's hiding, whose declarations it found (S28). -/
theorem lookupMember_bound (env : Elab.Env) (c : ClassId) (n : String) (mf : Elab.MemberFound)
    (h : env.lookupMember c n = some mf) :
    mf.found.decl.isSome ∧ Starts mf.found ∧
    (∀ v, mf.ent = some v → ∃ i ∈ mf.found.decls, ∃ w, env.entity i.val = some w ∧ v.var = w.var ∧ v.ty = w.ty ∧
      v.owner = w.owner) ∧
    (∀ v o, mf.ent = some v → v.owner = some o → mf.decl = o) := by
  unfold Elab.Env.lookupMember at h
  simp only at h
  generalize hf : (if (classifyAt env.log env.point env.access (.own c) n).decl.isSome = true then
      classifyAt env.log env.point env.access (.own c) n
    else classifyAt env.log env.point env.access (.member c) n) = f0 at h
  generalize hg : env.hideFound f0 = f at h
  cases hd : f.decl with
  | none => rw [hd] at h; simp at h
  | some x =>
    rw [hd] at h
    simp only [Option.map_some, Option.some.injEq] at h
    subst h
    refine ⟨by rw [hd]; rfl, ?_, ?_, ?_⟩
    · have hs : f0.decl.isSome = true := by rw [← hideFound_decl env f0, hg, hd]; rfl
      rw [← hg]
      apply hideFound_starts
      split at hf
      · subst hf; exact classifyAt_starts _ _ _ _ n c (.inr rfl) hs
      · subst hf; exact classifyAt_starts _ _ _ _ n c (.inl rfl) hs
    · intro v hv
      obtain ⟨i, hi, w, hw, h1, h2, h3⟩ := bound_some env _ v hv
      obtain ⟨j, hj, rfl⟩ := List.mem_map.mp hi
      exact ⟨j, hj, w, hw, h1, h2, h3⟩
    · intro v o hv ho
      simp only at hv
      simp only [hv, Option.bind_some, ho, Option.getD_some]

/-- A list `mapM` gives in `Option` holds only results of its function on elements of the list. -/
theorem mapM_some_mem {α β : Type} (f : α → Option β) :
    ∀ (l : List α) (r : List β), l.mapM f = some r → ∀ y ∈ r, ∃ x ∈ l, f x = some y
  | [], r, h => by
    simp only [List.mapM_nil] at h
    cases h
    simp
  | a :: l, r, h => by
    rw [List.mapM_cons] at h
    cases ha : f a with
    | none => simp [ha] at h
    | some b =>
      cases hl : l.mapM f with
      | none => simp [ha, hl] at h
      | some bs =>
        simp [ha, hl] at h
        subst h
        intro y hy
        rcases List.mem_cons.mp hy with rfl | hy
        · exact ⟨a, List.mem_cons_self .., ha⟩
        · obtain ⟨x, hx, hfx⟩ := mapM_some_mem f l bs hl y hy
          exact ⟨x, List.mem_cons_of_mem _ hx, hfx⟩

/-- (S28) The candidates of a member call are the member functions whose declarations the lookup set
holds after [namespace.udecl]/11's hiding ([over.match.funcs.general]/1), each the record the class that
declares it (`Cand.cls`) holds for its declaration's event: what the complete class says of it, or the
record bound at its point of declaration in a class being defined. A function a using-declarator names
is so bound to its own record, the FunId of the named function (MODEL.md 3: no new one). -/
theorem candidates_in_set (env : Elab.Env) (cls : ClassId) (set : List Nat)
    (homes : List (ClassId × List (Nat × Access))) (cs : List Elab.Cand) (h : env.candidates cls set homes = some cs) :
    ∀ c ∈ cs, ∃ i ∈ set, (∃ ci, env.cls? c.cls = some ci ∧ c.m ∈ ci.methods ∧ c.m.id = some i) ∨ (i, c.m) ∈ env.recs := by
  intro c hc
  unfold Elab.Env.candidates at h
  simp only at h
  generalize hset : env.hide homes set = set' at h
  obtain ⟨r, hm, rfl⟩ := Option.map_eq_some_iff.mp h
  · obtain ⟨y, hy, hcy⟩ := List.mem_flatten.mp hc
    obtain ⟨o, -, ho⟩ := mapM_some_mem _ _ r hm y hy
    try simp only at ho
    cases hms : env.ofClass set' o with
    | none => rw [hms] at ho; simp at ho
    | some ms =>
      rw [hms] at ho
      simp only [Option.map_some, Option.some.injEq] at ho
      subst ho
      obtain ⟨m, hmm, rfl⟩ := List.mem_map.mp hcy
      have hsub : ∀ i ∈ set', i ∈ set := by rw [← hset]; intro i hi; unfold Elab.Env.hide at hi; exact (List.mem_filter.mp hi).1
      unfold Elab.Env.ofClass at hms
      cases hci : env.cls? o with
      | some ci =>
        rw [hci] at hms
        simp only [Option.some.injEq] at hms
        subst hms
        rw [List.mem_filter] at hmm
        obtain ⟨hmm, hin⟩ := hmm
        cases hid : m.id with
        | none => rw [hid] at hin; simp at hin
        | some i =>
          rw [hid] at hin
          refine ⟨i, hsub i (by simpa using hin), .inl ⟨ci, ?_, hmm, ?_⟩⟩
          · simp [Elab.mkCand, hci]
          · simp [Elab.mkCand, hid]
      | none =>
        rw [hci] at hms
        simp only at hms
        split at hms
        · simp only [Option.some.injEq] at hms
          subst hms
          rw [List.mem_map] at hmm
          obtain ⟨⟨i, r⟩, hp, rfl⟩ := hmm
          rw [List.mem_filter] at hp
          obtain ⟨hp, hs⟩ := hp
          simp only [Bool.and_eq_true] at hs
          exact ⟨i, hsub i (by simpa using hs.1), .inr (by simpa [Elab.mkCand] using List.mem_reverse.mp hp)⟩
        · simp at hms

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
    mf.found.decl.isSome ∧ Starts mf.found ∧
    (∀ v, mf.ent = some v → ∃ i ∈ mf.found.decls, ∃ w, env.entity i.val = some w ∧ v.var = w.var ∧ v.ty = w.ty ∧
      v.owner = w.owner) ∧
    (∀ v o, mf.ent = some v → v.owner = some o → mf.decl = o) :=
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

/-! ### Namespaces (S24) -/

/-- The lookup set of the results of several searches united ([basic.lookup.unqual]/2,
[namespace.qual]/1; `Lookup.unite`) starts with the declaration it found, as each search's does. -/
theorem unite_starts (fs : List Found) (h : ∀ f ∈ fs, Starts f) (g : Found) (hg : unite fs = some g) : Starts g := by
  unfold unite at hg
  split at hg
  · simp at hg
  · simp only [Option.some.injEq] at hg
    subst hg
    exact h _ (by simp)
  · split at hg
    · simp only [Option.some.injEq] at hg
      subst hg
      rfl
    · simp only [Option.some.injEq] at hg
      subst hg
      rfl

/-- The results `searchAll` gives and records come from searches of scopes, so they start with the
declaration found. -/
theorem searchAll_starts (sa : Read → Log) (n : String) (w : Want) (r : Bool) :
    ∀ (xs : List ScopeId) (done : List (ScopeId × Option Found)), (∀ p ∈ done, ∀ f, p.2 = some f → Starts f) →
      (∀ o ∈ (run sa (searchAll n w r xs done)).1, ∀ f, o = some f → Starts f) ∧
      (∀ p ∈ (run sa (searchAll n w r xs done)).2, ∀ f, p.2 = some f → Starts f) := by
  intro xs
  induction xs with
  | nil => intro done h; simp only [searchAll, LookupProps.run_pure]; exact ⟨by simp, h⟩
  | cons x xs ih =>
    intro done h
    cases hl : done.lookup x with
    | some r =>
      simp only [searchAll, hl, LookupProps.run_bind, LookupProps.run_pure]
      have hr : ∀ f, r = some f → Starts f := by
        intro f hf
        subst hf
        have : ∃ p ∈ done, p.1 = x ∧ p.2 = some f := by
          clear ih h
          induction done with
          | nil => simp at hl
          | cons q qs ihq =>
            obtain ⟨a, b⟩ := q
            simp only [List.lookup] at hl
            by_cases hx : (x == a) = true
            · rw [hx] at hl; simp at hl; subst hl
              exact ⟨(a, some f), by simp, by simpa using (beq_iff_eq.mp hx).symm, rfl⟩
            · rw [Bool.not_eq_true] at hx; rw [hx] at hl
              obtain ⟨p, hp, h1, h2⟩ := ihq hl
              exact ⟨p, by simp [hp], h1, h2⟩
        obtain ⟨p, hp, -, h2⟩ := this
        exact h p hp f h2
      obtain ⟨h1, h2⟩ := ih done h
      exact ⟨fun o ho f hf => by
        simp only [List.mem_cons] at ho
        rcases ho with ho | ho
        · subst ho; exact hr f hf
        · exact h1 o ho f hf, h2⟩
    | none =>
      simp only [searchAll, hl, LookupProps.run_bind, LookupProps.run_pure, searchNs, LookupProps.run_ask]
      have hr : ∀ f, declOf (sa (.names x n)) w r = some f → Starts f := fun f hf => declOf_head _ _ _ f hf
      have hd : ∀ p ∈ done ++ [(x, declOf (sa (.names x n)) w r)], ∀ f, p.2 = some f → Starts f := by
        intro p hp f hf
        simp only [List.mem_append, List.mem_singleton] at hp
        rcases hp with hp | hp
        · exact h p hp f hf
        · subst hp; exact hr f hf
      obtain ⟨h1, h2⟩ := ih _ hd
      exact ⟨fun o ho f hf => by
        simp only [List.mem_cons] at ho
        rcases ho with ho | ho
        · subst ho; exact hr f hf
        · exact h1 o ho f hf, h2⟩

/-- What qualified lookup in a namespace keeps and gives starts with the declarations found. -/
def QStarts (r : List Found × QualState) : Prop :=
  (∀ f ∈ r.1, Starts f) ∧ ∀ p ∈ r.2.done, ∀ f, p.2 = some f → Starts f

theorem qualNs_starts (sa : Read → Log) (n : String) (w : Want) : ∀ fuel,
    (∀ x q, (∀ p ∈ q.done, ∀ f, p.2 = some f → Starts f) → QStarts (run sa (qualNs n w fuel x q))) ∧
    (∀ ms acc q, QStarts (acc, q) → QStarts (run sa (qualNs.qualEach n w fuel ms (acc, q)))) := by
  intro fuel
  induction fuel with
  | zero =>
    have p0 : ∀ x q, (∀ p ∈ q.done, ∀ f, p.2 = some f → Starts f) → QStarts (run sa (qualNs n w 0 x q)) :=
      fun _ _ h => by simp only [qualNs, LookupProps.run_pure]; exact ⟨by simp, h⟩
    refine ⟨p0, ?_⟩
    intro ms
    induction ms with
    | nil => intro acc q h; simp only [qualNs.qualEach, LookupProps.run_pure]; exact h
    | cons m ms ih =>
      intro acc q h
      simp only [qualNs.qualEach]
      split
      · exact ih _ _ h
      · simp only [LookupProps.run_bind]
        have := p0 m q h.2
        exact ih _ _ ⟨fun f hf => by
          simp only [List.mem_append] at hf
          rcases hf with hf | hf
          · exact h.1 f hf
          · exact this.1 f hf, this.2⟩
  | succ k ih =>
    have p1 : ∀ x q, (∀ p ∈ q.done, ∀ f, p.2 = some f → Starts f) → QStarts (run sa (qualNs n w (k + 1) x q)) := by
      intro x q hq
      simp only [qualNs, LookupProps.run_bind]
      obtain ⟨h1, h2⟩ := searchAll_starts sa n w true (run sa (inlineSet 1000 [x] [x])) q.done hq
      have hh : ∀ f ∈ (run sa (searchAll n w true (run sa (inlineSet 1000 [x] [x])) q.done)).1.filterMap id, Starts f := by
        intro f hf
        obtain ⟨o, ho, hof⟩ := List.mem_filterMap.mp hf
        exact h1 o ho f (by simpa using hof)
      split
      · simp only [LookupProps.run_pure]; exact ⟨hh, h2⟩
      · simp only [LookupProps.run_bind]
        exact ih.2 _ _ _ ⟨by simp, h2⟩
    refine ⟨p1, ?_⟩
    intro ms
    induction ms with
    | nil => intro acc q h; simp only [qualNs.qualEach, LookupProps.run_pure]; exact h
    | cons m ms ihm =>
      intro acc q h
      simp only [qualNs.qualEach]
      split
      · exact ihm _ _ h
      · simp only [LookupProps.run_bind]
        have := p1 m q h.2
        exact ihm _ _ ⟨fun f hf => by
          simp only [List.mem_append] at hf
          rcases hf with hf | hf
          · exact h.1 f hf
          · exact this.1 f hf, this.2⟩

/-- The declaration qualified lookup in a namespace finds, through its inline namespace set and the
namespaces using-directives nominate ([namespace.qual]/1), is the first of the lookup set it records:
so a qualified name of a namespace member is bound as an unqualified one is. -/
theorem inNs_starts (st : State) (s : ScopeId) (w : Want) (n : String) :
    (classify { st := st, lookup := .inNs s w } n).decls.head? = (classify { st := st, lookup := .inNs s w } n).id := by
  simp only [classify, Ctx.qctx, classifyQ, LookupProps.run_bind, LookupProps.run_pure]
  have := ((qualNs_starts st.answer n w 1000).1 s {} (by simp)).1
  cases hu : unite (run st.answer (qualNs n w 1000 s {})).1 with
  | none => rfl
  | some g => exact unite_starts _ this g hu

/-- An alias denotes its namespace ([namespace.alias]/4): a nested-name-specifier, a using-directive or
another alias that names it designates the namespace, as its namespace-name would, and two
namespace-names of one namespace denote one entity, which `unite` does not call ambiguous. -/
theorem alias_nsOf (ns : NsId) (s s' : ScopeId) :
    (Kind.nsAlias ns s).nsOf? = (Kind.nspace ns s).nsOf? ∧ (Kind.nsAlias ns s).sameEntity (.nspace ns s') = true := by
  simp [Kind.nsOf?, Kind.sameEntity]

/-- [basic.lookup.general]/1 as semantic analysis checks it (`Elab.Env.ambiguousRef`): a lookup set,
not of a class member, that is not ambiguous and has a declaration of an entity other than a function
(a variable, an enumerator, a parameter) has only that declaration, or (S26) declarations that all denote
one variable or one enumerator, as when a using-declarator names a declaration another search finds too
(`Elab.Env.oneEntity`); so the name is bound to that entity. -/
theorem notAmbiguous_single (env : Elab.Env) (r : Ref) (hn : r.naming = none) (ha : env.ambiguousRef r = false)
    (i : Nat) (hi : i ∈ r.decls) (he : (env.entity i).isSome) : r.decls = [i] ∨ env.oneEntity r.decls = true := by
  by_cases ho : env.oneEntity r.decls = true
  · exact .inr ho
  · left
    unfold Elab.Env.ambiguousRef at ha
    rw [hn] at ha
    have hany : (r.decls.any fun i => (env.entity i).isSome) = true := List.any_eq_true.mpr ⟨i, hi, he⟩
    rw [hany] at ha
    rw [Bool.not_eq_true] at ho
    rw [ho] at ha
    simp only [Option.isNone_none, Bool.true_and, Bool.and_true, Bool.not_false, decide_eq_false_iff_not, Nat.not_lt] at ha
    match hd : r.decls, ha with
    | [x], _ => rw [hd] at hi; simp at hi; subst hi; rfl
    | [], _ => rw [hd] at hi; simp at hi
    | _ :: _ :: _, h => simp at h

/-- Binding reads only the lookup set: whether the name was qualified or parenthesized, and the point
argument-dependent lookup searches from, do not change the entity a name is bound to. -/
theorem bound_flags (env : Elab.Env) (r : Ref) (q pa : Bool) (pt : Nat) :
    env.bound { r with qualified := q, paren := pa, point := pt } = env.bound r := rfl

/-! ### Names found through using-declarators (S26) -/

/-- The lookup set of a search is drawn from the declarations `declsOf` gives. -/
theorem declOf_decls_sub (evs : Log) (w : Want) (r : Bool) (f : Found) (h : declOf evs w r = some f) :
    ∀ i ∈ f.decls, ∃ x ∈ declsOf evs w r, x.1 = i := by
  unfold declOf at h
  simp only at h
  split at h
  · rename_i j k tail heq
    simp only [Option.some.injEq] at h
    subst h
    intro i hi
    simp only [List.mem_map] at hi
    obtain ⟨x, hx, rfl⟩ := hi
    refine ⟨x, ?_, rfl⟩
    split at hx
    · exact (List.mem_filter.mp hx).1
    · exact hx
  · simp at h

/-- A name found by a search is bound to the declarations of the scope's own events or to those its
using-declarators name ([basic.lookup.general]/3), never to a using-declarator's event: so, by `bound_some`,
the entity it denotes is the entity of a declaration the using-declarator names (the using-declaration
introduces none, MODEL.md 3). -/
theorem declOf_decls_origin (evs : Log) (w : Want) (r : Bool) (f : Found) (h : declOf evs w r = some f) :
    ∀ i ∈ f.decls, (∃ p ∈ evs, p.1 = i ∧ ∃ s n k, p.2 = .decl s n k) ∨
      (∃ p ∈ evs, ∃ s n k, p.2 = .usingDecl s n k i) := by
  intro i hi
  obtain ⟨x, hx, rfl⟩ := declOf_decls_sub evs w r f h i hi
  rcases LookupProps.declsOf_origin evs w r x hx with ⟨p, hp, h1, s, n, h2⟩ | ⟨p, hp, s, n, h2⟩
  · exact .inl ⟨p, hp, h1, s, n, x.2, h2⟩
  · exact .inr ⟨p, hp, s, n, x.2, h2⟩

/-- And a using-declarator of the scope that names a declaration of a kind the search considers has it
found: the lookup set of an unqualified or qualified search that finds the using-declarator's name has
the declaration it names (when that is of the kind of the set, [basic.lookup.general]/4). -/
theorem declOf_using_found (evs : Log) (w : Want) (p : EventId × Event) (hp : p ∈ evs) (s : ScopeId) (n : String)
    (k : Lookup.Kind) (t : EventId) (he : p.2 = .usingDecl s n k t) (hw : w.ok k = true) :
    ∃ f, declOf evs w = some f ∧ ∃ y ∈ f.named, y.1 = t := by
  obtain ⟨y, hy, hyt⟩ := LookupProps.declsOf_using evs w p hp s n k t he hw
  unfold declOf
  simp only
  split
  · rename_i j k' tail heq
    exact ⟨_, rfl, y, hy, hyt⟩
  · rename_i heq
    exfalso
    split at heq
    · rename_i hany
      obtain ⟨z, hz, hzt⟩ := List.any_eq_true.mp hany
      have : z ∈ (declsOf evs w true).filter (fun x => !x.2.isType) := List.mem_filter.mpr ⟨hz, hzt⟩
      rw [heq] at this; simp at this
    · rw [heq] at hy; simp at hy

/-! (S29) Constructor candidates with inheriting constructors ([namespace.udecl]/13, [over.match.funcs.general]/9,
[over.match.best.general]/2). -/

/-- The candidates for `n` arguments are constructors of the class, each with its index: the exclusion of
[over.match.funcs.general]/9 and `explicit` in copy-initialization only remove candidates. -/
theorem ctorCands_sublist (ci : Elab.ClassInfo) (n : Nat) (ctx : Elab.InitCtx) :
    (Elab.ctorCands ci n ctx).Sublist ci.ctors.zipIdx :=
  List.filter_sublist

/-- Without inherited constructors the candidates are S28's: those with `n` parameters, the explicit ones
not in a copy-initialization; S91: and without a defaulted move constructor defined as deleted, which
[over.match.funcs.general]/9 excludes (none before S91). -/
theorem ctorCands_no_inherited (ci : Elab.ClassInfo) (n : Nat) (ctx : Elab.InitCtx)
    (h : ∀ c ∈ ci.ctors, c.inh = none) (hm : ∀ c ∈ ci.ctors, c.move = false) :
    Elab.ctorCands ci n ctx = ci.ctors.zipIdx.filter fun (c, _) => c.params.length == n && (ctx != .copy || !c.explicit) := by
  unfold Elab.ctorCands
  apply List.filter_congr
  intro x hx
  have hc : x.1 ∈ ci.ctors := (List.mem_zipIdx hx).2.2 ▸ List.getElem_mem _
  simp [h x.1 hc, hm x.1 hc]

/-- Without a class for any candidate (no inherited constructor among them), the choice among constructors is
S28's, by the conversion sequences alone (`Overload.betterCtor` is then `betterFunction`). -/
theorem chooseCtorOf_none (viable : List (Nat × List Overload.Ics)) :
    Elab.chooseCtorOf (viable.map fun x => (x.1, x.2, none)) = Elab.choose viable := by
  unfold Elab.chooseCtorOf Elab.choose
  simp only [List.length_map, List.getElem?_map, Option.map_map]
  have hg : (fun (i j : Nat) => Overload.betterCtor
            ((Option.map ((fun (x : Nat × List Overload.Ics × Option Overload.CtorOrigin) => x.snd) ∘
              fun (x : Nat × List Overload.Ics) => (x.fst, x.snd, (none : Option Overload.CtorOrigin))) viable[i]?).getD ([], none))
            ((Option.map ((fun (x : Nat × List Overload.Ics × Option Overload.CtorOrigin) => x.snd) ∘
              fun (x : Nat × List Overload.Ics) => (x.fst, x.snd, (none : Option Overload.CtorOrigin))) viable[j]?).getD ([], none))) =
      (fun (i j : Nat) => Overload.betterFunction ((Option.map (fun (x : Nat × List Overload.Ics) => x.snd) viable[i]?).getD [])
            ((Option.map (fun (x : Nat × List Overload.Ics) => x.snd) viable[j]?).getD [])) := by
    funext i j
    cases viable[i]? <;> cases viable[j]? <;> simp [Overload.betterCtor, Overload.betterFunction]
  rw [hg]
  split
  · rename_i i _
    cases viable[i]? <;> simp
  · simp

/-! ### Using-declarators naming `operator=` (S30) -/

/-- Without a using-declarator naming `operator=` in the class, the candidates of an assignment are S29's: the
class's own assignment operators, a defaulted move assignment operator defined as deleted excepted (S91: defaulted, so a
deleted one the program declares stays), each a direct member of the class with its declared access, at its place in
`ClassInfo.assigns`. -/
theorem assignCands_none (ci : Elab.ClassInfo) (h : ci.usingAssigns = []) :
    Elab.assignCands ci = (ci.assigns.zipIdx.filter fun (a, _) => !(a.move && a.defaulted && a.deleted)).map
      fun (a, k) => (({ a := a, cls := ci.id, access := a.access } : Elab.AssignCand), k) := by
  unfold Elab.assignCands Elab.ClassInfo.assignSet
  rw [h, List.append_nil, List.zipIdx_map, List.filter_map]
  rfl

/-- Every candidate of an assignment is in the result of the search for `operator=` in the class: one of the
class's own assignment operators, or one its using-declarators name. -/
theorem assignCands_in_set (ci : Elab.ClassInfo) (c : Elab.AssignCand × Nat) (hc : c ∈ Elab.assignCands ci) :
    (c.1.a ∈ ci.assigns ∧ c.1.cls = ci.id ∧ c.1.via = false) ∨ c.1 ∈ ci.usingAssigns := by
  unfold Elab.assignCands at hc
  have hm : c.1 ∈ ci.assignSet := (List.mem_zipIdx (List.mem_filter.mp hc).1).2.2 ▸ List.getElem_mem _
  unfold Elab.ClassInfo.assignSet at hm
  rcases List.mem_append.mp hm with h | h
  · obtain ⟨a, ha, he⟩ := List.mem_map.mp h
    left
    rw [← he]
    exact ⟨ha, rfl, rfl⟩
  · exact .inr h

/-- [namespace.udecl]/11 only removes: each assignment operator a using-declarator of class `x` names is one the
search in its base class finds, and none of them corresponds, as a member of `x`, to one of the class's own. -/
theorem namedAssigns_from_base (env : Elab.Env) (x : ClassId) (own : List Elab.AssignInfo) (us : List AssignUsing)
    (u : AssignUsing) (cs : List Elab.AssignCand) (hu : (u, cs) ∈ Elab.namedAssigns env x own us) :
    u ∈ us ∧ ∀ c ∈ cs, (∃ bi, env.cls? u.base = some bi ∧ c ∈ bi.assignSet) ∧
      ¬ (own.any fun o => (c.a.keyIn x).same (o.keyIn x)) := by
  unfold Elab.namedAssigns at hu
  obtain ⟨u', hu', he⟩ := List.mem_map.mp hu
  simp only [Prod.mk.injEq] at he
  obtain ⟨rfl, rfl⟩ := he
  refine ⟨hu', fun c hc => ?_⟩
  have hf := List.mem_filter.mp hc
  refine ⟨?_, by simpa using hf.2⟩
  cases hb : env.cls? u'.base with
  | none => simp [hb] at hf
  | some bi => exact ⟨bi, rfl, by simpa [hb] using hf.1⟩

/-- The using-declarators' assignment operators, once checked, are those `namedCands` gives: those named, each
with the access of its using-declarator, marked as found through one. -/
theorem checkAssignUsings_ok (env : Elab.Env) (x : ClassId) (named : List (AssignUsing × List Elab.AssignCand))
    (cs : List Elab.AssignCand) (h : Elab.checkAssignUsings env x named = .ok cs) : cs = Elab.namedCands named := by
  unfold Elab.checkAssignUsings at h
  split at h <;> simp_all

/-- Each assignment operator a using-declarator names is one it names (same function, `FunId`, and class), with
the using-declarator's access, and found through it: no new function (MODEL.md 3). -/
theorem namedCands_mem (named : List (AssignUsing × List Elab.AssignCand)) (c : Elab.AssignCand)
    (hc : c ∈ Elab.namedCands named) :
    ∃ u cs, (u, cs) ∈ named ∧ ∃ c' ∈ cs, c.a = c'.a ∧ c.cls = c'.cls ∧ c.access = u.access ∧ c.via = true := by
  unfold Elab.namedCands at hc
  obtain ⟨⟨u, cs⟩, hu, hm⟩ := List.mem_flatMap.mp hc
  obtain ⟨c', hc', he⟩ := List.mem_map.mp hm
  exact ⟨u, cs, hu, c', hc', by rw [← he], by rw [← he], by rw [← he], by rw [← he]⟩

/-- Without using-declarators naming `operator=`, the class names none. -/
theorem checkAssignUsings_none (env : Elab.Env) (x : ClassId) :
    Elab.checkAssignUsings env x (Elab.namedAssigns env x [] []) = .ok [] := by
  simp [Elab.checkAssignUsings, Elab.namedAssigns, Elab.assignUsingsOk, Elab.namedCands, pure, Except.pure]


/-! ### Access through member using-declarators naming enumerators (S35) -/

/-- (S35) Without a member using-declarator among the homes of a name found in a class scope, the binding is
S34's: only an enumerator that is no class member and that a class's using-declarator names (`using E::a;`,
`using enum E;`) is now seen as found in that class, so access control applies to the using-declarator
([class.access.general]/4, [namespace.udecl]/16). -/
theorem bound_without_using (env : Elab.Env) (r : Ref) (h : ∀ x ∈ r.homes, x.2 = []) :
    env.bound r = (r.decls.findSome? env.entity).map fun v =>
      match r.naming, v.owner with
      | some n, some o => if n != o then { v with via := some (n, o) } else v
      | _, _ => v := by
  have hh : r.homes.any (fun x => !x.2.isEmpty) = false := by
    rw [List.any_eq_false]
    intro x hx
    simp [h x hx]
  unfold Elab.Env.bound
  congr 1
  funext v
  split
  · rename_i h1 h2; simp only [h1, h2]
  · rename_i h1 h2; simp only [h1, h2, hh, Bool.false_eq_true, ite_false]
  · rename_i hno _
    split
    · rename_i n o h4 h5; exact absurd h5 (hno n o h4)
    · rfl

/-- (S35) And one found through a member using-declarator of the class it was found in is named as found in
that class: `Env.memberOkIn` checks it with the using-declarators' accesses (`Env.homesOf`). -/
theorem bound_via_using (env : Elab.Env) (r : Ref) (n : ClassId) (v : Elab.VarInfo)
    (hv : r.decls.findSome? env.entity = some v) (hn : r.naming = some n) (ho : v.owner = none)
    (hu : r.homes.any (fun x => !x.2.isEmpty) = true) :
    env.bound r = some { v with via := some (n, n) } := by
  simp [Elab.Env.bound, hv, hn, ho, hu]

end BindingProps
