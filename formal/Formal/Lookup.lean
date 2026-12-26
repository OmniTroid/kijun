import Formal.Reuse
import Cxx.Sema.Lookup
/-! Properties of the event log and of the classification query (`Cxx/Sema/Lookup.lean`;
MODEL.md 2.1 and 5).

- `answer_append`: an event that answers no read leaves every read's answer unchanged; this is
  what `Read.matches`, generated from `schema/events.schema`, is for.
- `classify_reuse`: the classification depends only on the reads it recorded: at a later point
  with the same context, whose log extends the earlier one by events that answer none of those
  reads, it gives the same answer and records the same reads (MODEL.md 5, tracked).
- `memo_valid`: so a remembered answer whose `Memo.valid` holds is the answer.
- `*_extends`: each way of entering a declaration only appends to the log (MODEL.md 2.1,
  monotone), and `after` keeps the inner log; so do a using-directive and the definitions of inline
  and unnamed namespaces with the directive they insert (S25).
- `directives_matches`: the read of the using-directives of a scope (S25) is answered by exactly the
  `usingDirective` events that inhabit it, so `classify_reuse` covers the lookups that read them.
- `unqualQ_none`, `classify_unqual_none`, `classify_inNs_none`: in a log with no using-directive,
  unqualified lookup is the search of each scope of the chain in turn and qualified lookup in a
  namespace the search of its scope, S24's lookups (MODEL.md 2.3's [I] before S25, as theorems).
- `qualNs_ok`, `classify_inNs_ok`: qualified lookup in a namespace through using-directives makes
  each namespace the root of at most one qualified lookup, so it ends on a cycle of directives, and
  searches each scope at most once ([namespace.qual]/1, /3).
- (S26) `names_matches`: the read of a name's declarations in a scope is answered by its `decl` and
  `usingDecl` events, so `classify_reuse` covers the lookups that find a using-declarator with no new read;
  `declsOf_none`, `declOf_none`, `usingTargets_none`: with no using-declarator, every search is S25's (in a
  log of distinct IDs where no class is declared after another declaration of its name in one scope);
  `declsOf_origin`, `declsOf_using`: a search finds the scope's declarations and the ones its
  using-declarators name, each in place of the using-declarator ([basic.lookup.general]/3);
  `declsOf_not_using`, `namesDecls_add`: replacement is idempotent, no declaration a search finds being a
  using-declarator when those of the log name declarations that are not; `declareUsing_extends`.
- (S31) `keptMembers_same`, `memberSet_same`, `homeOf_same`: when the members of a name in a class are all
  types or all non-types, [basic.lookup.general]/4 in the class search discards none, so the lookup set and its
  home are S30's (`memberSetS30`, `homeOfS30`, the members of the latest one's kind): every program without a
  type and a non-type of one name in a class scope keeps its lookup sets; `inScope_class_same`: and the
  innermost lookup there finds what it found before. The reuse theorem (`classify_reuse`) is unchanged: S31
  adds no event and no read, the reads `names` and `member` answering the same events.
- (S35) `declsIn_matches`: the new read of the declarations of a scope is answered by exactly the `decl`
  events that bind a name there, so `classify_reuse` covers the lookup of an enumeration's enumerators
  (`enumerators`) with `matches` as generated; `enumerators_reads`: that lookup makes only that read;
  `enumerators_found`, `enumerators_mem`, `enumerators_complete`: it gives exactly the enumerators the log
  declares in the enumeration's scope, with their names, in the order of the enumerator-list;
  `declsOf_usings_only`: a search whose events are the using-declarators a using-enum-declaration commits
  finds the declarations they name. -/
namespace LookupProps
open Cxx Cxx.Lookup Cxx.Query

/-- The answer to a read over appended events is that over the old log when none of the new
events answers it. -/
theorem answer_append (ext log : Log) (r : Read) (h : ∀ p ∈ ext, r.matches p.2 = false) :
    answer (ext ++ log) r = answer log r := by
  unfold answer
  rw [List.filter_append]
  have : ext.filter (fun p => r.matches p.2) = [] := List.filter_eq_nil_iff.mpr fun p hp => by simp [h p hp]
  rw [this, List.nil_append]

/-- Tracked reuse of a classification ([basic.lookup.general]/2 and MODEL.md 5): if the log at
the later point is the earlier one with events `ext` appended, the context (σ, α and the lookup)
is the same, and no event of `ext` answers a read the earlier classification made, the
classification is the same. -/
theorem classify_reuse (cx cx' : Ctx) (n : String) (ext : Log)
    (hlog : cx'.st.log = ext ++ cx.st.log) (hcx : cx'.qctx = cx.qctx)
    (hnone : ∀ p ∈ ext, ∀ r ∈ (classifyTraced cx n).2, r.matches p.2 = false) :
    classify cx' n = classify cx n := by
  unfold classify
  rw [hcx]
  apply Reuse.reuse_of_reads
  intro r hr
  show answer cx'.st.log r = answer cx.st.log r
  rw [hlog]
  exact answer_append ext cx.st.log r fun p hp => hnone p hp r hr

/-- And it reads the same. -/
theorem classifyTraced_reuse (cx cx' : Ctx) (n : String) (ext : Log)
    (hlog : cx'.st.log = ext ++ cx.st.log) (hcx : cx'.qctx = cx.qctx)
    (hnone : ∀ p ∈ ext, ∀ r ∈ (classifyTraced cx n).2, r.matches p.2 = false) :
    classifyTraced cx' n = classifyTraced cx n := by
  have hans : ∀ r ∈ (classifyTraced cx n).2, cx'.st.answer r = cx.st.answer r := fun r hr => by
    show answer cx'.st.log r = answer cx.st.log r
    rw [hlog]
    exact answer_append _ _ r fun p hp => hnone p hp r hr
  unfold classifyTraced runTraced at *
  rw [hcx]
  have ht : trace cx'.st.answer (classifyQ cx.qctx n) = trace cx.st.answer (classifyQ cx.qctx n) :=
    Reuse.trace_reuse _ _ _ fun p hp => by
      rw [Reuse.trace_answers _ _ p hp]
      exact hans p.1 (List.mem_map.mpr ⟨p, hp, rfl⟩)
  rw [ht, Reuse.reuse_of_reads _ _ _ hans]

/-- The events since a point are a prefix of the log (it is latest first). -/
theorem since_prefix (st : State) (k : Nat) : ∃ rest, st.log = st.since k ++ rest :=
  ⟨st.log.dropWhile (·.1.val ≥ k), (List.takeWhile_append_dropWhile).symm⟩

/-- A remembered classification that is still valid is the classification: when the log at the
later point is the log it was made at with the events since its point appended. -/
theorem memo_valid (cx cx' : Ctx) (n : String)
    (hlog : cx'.st.log = cx'.st.since cx.st.len ++ cx.st.log)
    (hv : (Memo.make cx n).valid cx' n = true) :
    classify cx' n = (Memo.make cx n).found := by
  simp only [Memo.valid, Memo.make, Bool.and_eq_true, beq_iff_eq, List.all_eq_true] at hv
  obtain ⟨⟨hcx, -⟩, hnone⟩ := hv
  show classify cx' n = (classifyTraced cx n).1
  have := classify_reuse cx cx' n _ hlog hcx.symm fun p hp r hr => by
    have := hnone p hp r hr
    simpa using this
  rw [this]
  rfl

/-! ### The log only grows (MODEL.md 2.1) -/

/-- `st'` extends `st`: its log is that of `st` with events appended. -/
def Extends (st' st : State) : Prop := ∃ ext, st'.log = ext ++ st.log

theorem extends_refl (st : State) : Extends st st := ⟨[], rfl⟩

theorem extends_trans {a b c : State} (h1 : Extends a b) (h2 : Extends b c) : Extends a c := by
  obtain ⟨e1, h1⟩ := h1
  obtain ⟨e2, h2⟩ := h2
  exact ⟨e1 ++ e2, by rw [h1, h2, List.append_assoc]⟩

theorem add_extends (st : State) (e : Event) : Extends (st.add e) st := ⟨[(⟨st.len⟩, e)], rfl⟩

theorem declare_extends (st : State) (n : String) (k : Lookup.Kind) : Extends (st.declare n k) st := by
  unfold State.declare
  split <;> exact add_extends _ _

theorem declareMember_extends (st : State) (c : ClassId) (a : Access) (n : String) (k : Lookup.Kind) :
    Extends (st.declareMember c a n k) st := add_extends _ _

theorem declareClass_extends (st : State) (c : ClassId) (n : String) (u : Bool) (o : Option ClassId) :
    Extends (st.declareClass c n u o) st := by
  unfold State.declareClass
  split
  · exact extends_refl _
  · exact add_extends _ _

theorem beginDefinition_extends (st : State) (c : ClassId) (b : List (ClassId × Access)) (f : Bool) :
    Extends (st.beginDefinition c b f) st := add_extends _ _

theorem complete_extends (st : State) (c : ClassId) : Extends (st.complete c) st := add_extends _ _

theorem enter_extends (st : State) (r : Region) : Extends (st.enter r) st :=
  ⟨[(⟨st.len⟩, .scope r false)], rfl⟩

theorem enterGuarded_extends (st : State) : Extends st.enterGuarded st :=
  ⟨[(⟨st.len⟩, .scope .block true)], rfl⟩

/-- Entering a scope again commits no event. -/
theorem reenter_log (st : State) (sc : Scope) : (st.reenter sc).log = st.log := rfl

theorem foldl_reenter_log (l : List Scope) (st : State) :
    (l.foldl (fun st sc => st.reenter sc) st).log = st.log := by
  induction l generalizing st with
  | nil => rfl
  | cons x xs ih => exact (ih (st.reenter x)).trans (reenter_log st x)

/-- Entering the scopes of a namespace and of those enclosing it again commits no event. -/
theorem inNamespace_log (st : State) (s : ScopeId) : (st.inNamespace s).log = st.log := by
  unfold State.inNamespace
  exact foldl_reenter_log _ _

theorem foldl_enter_extends (cs : List ClassId) (s0 st : State) (h : Extends s0 st) :
    Extends (cs.foldl (fun s x => s.enter (.cls x)) s0) st := by
  induction cs generalizing s0 with
  | nil => exact h
  | cons x xs ih => exact ih _ (extends_trans (enter_extends s0 _) h)

theorem inClass_extends (st : State) (c : ClassId) : Extends (st.inClass c) st := by
  unfold State.inClass
  apply foldl_enter_extends
  split
  · exact ⟨[], by rw [inNamespace_log]; rfl⟩
  · exact extends_refl st

/-- Introducing a namespace appends its declaration and the event that opens its scope. -/
theorem introduceNamespace_extends (st : State) (n : String) : Extends (st.introduceNamespace n).1 st := by
  unfold State.introduceNamespace
  generalize st.namespaces.declare (.named st.innermost.id n) = r
  obtain ⟨t, ns⟩ := r
  exact ⟨[_, _], rfl⟩

/-- After a scope ends, the state has the log of the inner state. -/
theorem after_log (outer inner : State) : (outer.after inner).log = inner.log := rfl

theorem after_extends (outer inner : State) (h : Extends inner outer) : Extends (outer.after inner) outer := h

/-- Leaving out the innermost scope, or adding access regions, changes only the context. -/
theorem withoutInnermost_log (st : State) : st.withoutInnermost.log = st.log := rfl
theorem accessOf_log (st : State) (c : ClassId) : (st.accessOf c).log = st.log := rfl

end LookupProps

/-! ### Namespaces (S24) -/

namespace LookupProps
open Cxx Cxx.Lookup Cxx.Query

/-- The search argument-dependent lookup makes of an associated namespace ([basic.lookup.argdep]/4)
reads only the declarations of the name in its scope: using-directives there are not followed. -/
theorem fnsIn_reads (cx : Ctx) (s : ScopeId) (n : String) (h : cx.lookup = .fnsIn s) :
    (classifyTraced cx n).2 = [.names s n] := by
  simp [classifyTraced, runTraced, Ctx.qctx, h, classifyQ, trace, ask, bind, Query.bind, pure]

/-! ### Using-directives (S25) -/

/-- The read of the using-directives of scope `s` is answered by the `usingDirective` events that
inhabit `s`, and by no other event. -/
theorem directives_matches (s : ScopeId) (e : Event) :
    (Read.directives s).matches e = true ↔ ∃ ns t enc i, e = .usingDirective s ns t enc i := by
  cases e <;> simp [Read.matches]
  exact eq_comm

theorem run_bind {R V α β : Type} (s : R → V) (q : Query R V α) (f : α → Query R V β) :
    run s (q >>= f) = run s (f (run s q)) := by
  induction q with
  | ret a => rfl
  | read r k ih => exact ih (s r)

theorem run_pure {R V α : Type} (s : R → V) (a : α) : run s (pure a : Query R V α) = a := rfl

theorem run_ask {R V : Type} (s : R → V) (r : R) : run s (ask r : Query R V V) = s r := rfl

/-- A log without using-directives: no event of it is a `usingDirective`, the one implicit for an
unnamed or inline namespace included. -/
def NoDirectives (log : Log) : Prop := ∀ p ∈ log, ∀ s ns t e i, p.2 ≠ .usingDirective s ns t e i

/-- In such a log every scope is inhabited by no using-directive. -/
theorem directives_none (log : Log) (h : NoDirectives log) (s : ScopeId) : answer log (.directives s) = [] := by
  unfold answer
  apply List.filter_eq_nil_iff.mpr
  intro p hp
  cases hq : p.2 with
  | usingDirective a b c d e => exact absurd hq (h p hp a b c d e)
  | _ => simp [Read.matches]

theorem directivesOf_nil : directivesOf [] = [] := rfl

/-- With no directives, no namespace is nominated: `activeFrom` adds nothing. -/
theorem activeFrom_none (log : Log) (h : NoDirectives log) :
    ∀ fuel todo acc, run (answer log) (activeFrom fuel todo acc) = acc := by
  intro fuel
  induction fuel with
  | zero => intro todo acc; rfl
  | succ k ih =>
    intro todo acc
    cases todo with
    | nil => rfl
    | cons x xs =>
      simp only [activeFrom, run_bind, run_ask, directives_none log h, directivesOf_nil, List.map_nil,
        List.foldl_nil, List.append_nil]
      exact ih _ _

/-- [basic.lookup.unqual]/2 without using-directives: the unqualified search of a scope is the search
of that scope, so unqualified name lookup is the search of each scope of the chain in turn, from the
innermost, S24's `searchChain` (the [I] of MODEL.md 2.3 before S25, as a theorem). -/
theorem unqualQ_none (log : Log) (h : NoDirectives log) (cx : QCtx) (n : String) (w : Want) :
    ∀ chain searched, run (answer log) (unqualQ cx n w chain [] searched) = run (answer log) (searchChain cx n w chain) := by
  intro chain
  induction chain with
  | nil => intro _; rfl
  | cons s rest ih =>
    intro searched
    have hp : run (answer log) (activeIn s []) = [] := by
      unfold activeIn
      split
      · exact activeFrom_none log h _ _ _
      · rfl
    simp only [unqualQ, searchChain, run_bind, hp, List.filter_nil, List.map_nil, List.mapM_nil, run_pure,
      List.filterMap_nil, List.append_nil]
    cases hs : run (answer log) (searchScope cx s n w) with
    | none => simp only [Option.toList, unite]; exact ih _
    | some f => simp only [Option.toList, unite]

/-- So the classification by unqualified lookup, type-only lookup or the lookup of a name before `::`
is S24's in a state whose log has no using-directive. -/
theorem classify_unqual_none (st : State) (h : NoDirectives st.log) (n : String) (l : Lookup) (w : Want)
    (hl : (l = .unqual ∧ w = .all) ∨ (l = .typeOnly ∧ w = .types) ∨ (l = .nested ∧ w = .nested)) :
    classify { st := st, lookup := l } n = run st.answer (searchChain { scopes := st.scopes, access := st.access, any := st.any, lookup := l } n w st.scopes) := by
  rcases hl with ⟨rfl, rfl⟩ | ⟨rfl, rfl⟩ | ⟨rfl, rfl⟩ <;>
    exact unqualQ_none st.log h _ n _ st.scopes []

/-- With no directives a namespace's inline namespace set is empty: `inlineSet` gives what it started
with. -/
theorem inlineSet_none (log : Log) (h : NoDirectives log) :
    ∀ fuel todo acc, run (answer log) (inlineSet fuel todo acc) = acc := by
  intro fuel
  induction fuel with
  | zero => intro todo acc; rfl
  | succ k ih =>
    intro todo acc
    cases todo with
    | nil => rfl
    | cons x xs =>
      simp only [inlineSet, run_bind, run_ask, directives_none log h, directivesOf_nil, List.filter_nil,
        List.map_nil, List.foldl_nil, List.append_nil]
      exact ih _ _

/-- [namespace.qual]/1 without using-directives and inline namespaces: qualified lookup in a namespace
is the search of its scope, S24's lookup `inNs` (`inNs_reads` before S25). -/
theorem classify_inNs_none (st : State) (h : NoDirectives st.log) (s : ScopeId) (w : Want) (n : String) :
    classify { st := st, lookup := .inNs s w } n = (declOf (st.answer (.names s n)) w).getD {} := by
  have e : st.answer = answer st.log := rfl
  simp only [classify, Ctx.qctx, classifyQ, qualNs, run_bind, e]
  rw [inlineSet_none st.log h]
  simp only [searchAll, List.lookup, run_bind, searchNs, run_ask, run_pure]
  cases hd : declOf (answer st.log (.names s n)) w with
  | none =>
    simp [List.mapM, List.mapM.loop, run_bind, run_ask, run_pure, directives_none st.log h, directivesOf_nil,
      qualNs.qualEach, unite]
  | some f => simp [unite, run_pure]

/-! ### The namespace-qualified search ends on a cycle and searches each scope once ([namespace.qual]/1, /3) -/

theorem lookup_none_not_mem {α β : Type} [BEq α] [LawfulBEq α] (x : α) :
    ∀ (l : List (α × β)), l.lookup x = none → x ∉ l.map (·.1) := by
  intro l
  induction l with
  | nil => intro _; simp
  | cons p ps ih =>
    intro h
    obtain ⟨a, b⟩ := p
    simp only [List.lookup] at h
    by_cases hx : (x == a) = true
    · rw [hx] at h; simp at h
    · rw [Bool.not_eq_true] at hx
      rw [hx] at h
      simp only [List.map_cons, List.mem_cons, not_or]
      exact ⟨fun e => by subst e; simp at hx, ih h⟩

/-- `searchAll` records a result only for a scope it has none for, so each scope is searched once. -/
theorem searchAll_done (sa : Read → Log) (n : String) (w : Want) (r : Bool) :
    ∀ (xs : List ScopeId) (done : List (ScopeId × Option Found)), (done.map (·.1)).Nodup →
      ((run sa (searchAll n w r xs done)).2.map (·.1)).Nodup := by
  intro xs
  induction xs with
  | nil => intro done h; exact h
  | cons x xs ih =>
    intro done h
    cases hl : done.lookup x with
    | some r => simp only [searchAll, hl, run_bind, run_pure]; exact ih _ h
    | none =>
      simp only [searchAll, hl, run_bind, run_pure]
      apply ih
      rw [List.map_append, List.nodup_append]
      refine ⟨h, by simp, ?_⟩
      intro a ha b hb
      simp at hb
      subst hb
      intro e
      subst e
      exact lookup_none_not_mem a done hl ha

/-- What `qualNs` keeps: the namespaces made roots and the scopes searched, each once. -/
def _root_.Cxx.Lookup.QualState.ok (q : QualState) : Prop := q.roots.Nodup ∧ (q.done.map (·.1)).Nodup

/-- [namespace.qual]/1, /3: a qualified lookup in a namespace makes no namespace the root of two
qualified lookups (a namespace nominated again, through a cycle of using-directives or otherwise, is
not entered again, so the search ends) and searches no scope twice. -/
theorem qualNs_ok (sa : Read → Log) (n : String) (w : Want) : ∀ fuel,
    (∀ x q, x ∉ q.roots → q.ok → (run sa (qualNs n w fuel x q)).2.ok) ∧
    (∀ ms acc q, q.ok → (run sa (qualNs.qualEach n w fuel ms (acc, q))).2.ok) := by
  intro fuel
  induction fuel with
  | zero =>
    have p0 : ∀ x q, x ∉ q.roots → q.ok → (run sa (qualNs n w 0 x q)).2.ok := fun _ _ _ h => by
      simp only [qualNs, run_pure]; exact h
    refine ⟨p0, ?_⟩
    intro ms
    induction ms with
    | nil => intro acc q h; simp only [qualNs.qualEach, run_pure]; exact h
    | cons m ms ih =>
      intro acc q h
      simp only [qualNs.qualEach]
      split
      · exact ih _ _ h
      · simp only [run_bind]
        exact ih _ _ (p0 _ _ (by rename_i hc; intro hm; apply hc; simpa using hm) h)
  | succ k ih =>
    have p1 : ∀ x q, x ∉ q.roots → q.ok → (run sa (qualNs n w (k + 1) x q)).2.ok := by
      intro x q hx hq
      simp only [qualNs, run_bind]
      have hr : (q.roots ++ [x]).Nodup := by
        rw [List.nodup_append]
        exact ⟨hq.1, by simp, fun a ha b hb => by simp at hb; subst hb; intro e; subst e; exact hx ha⟩
      have hd := searchAll_done sa n w true (run sa (inlineSet 1000 [x] [x])) q.done hq.2
      split
      · simp only [run_pure]; exact ⟨hr, hd⟩
      · simp only [run_bind]
        exact ih.2 _ _ _ ⟨hr, hd⟩
    refine ⟨p1, ?_⟩
    intro ms
    induction ms with
    | nil => intro acc q h; simp only [qualNs.qualEach, run_pure]; exact h
    | cons m ms ihm =>
      intro acc q h
      simp only [qualNs.qualEach]
      split
      · exact ihm _ _ h
      · simp only [run_bind]
        exact ihm _ _ (p1 _ _ (by rename_i hc; intro hm; apply hc; simpa using hm) h)

/-- So the qualified lookup of a classification (`inNs`), which starts with no roots and no searches. -/
theorem classify_inNs_ok (sa : Read → Log) (n : String) (w : Want) (s : ScopeId) :
    (run sa (qualNs n w 1000 s {})).2.ok :=
  (qualNs_ok sa n w 1000).1 s {} (by simp) ⟨List.nodup_nil, List.nodup_nil⟩

/-! ### The new events only append (S25) -/

theorem usingDirective_extends (st : State) (ns : NsId) (s : ScopeId) (i : Bool) :
    Extends (st.usingDirective ns s i) st := add_extends _ _

/-- A using-declarator only appends its events (S26). -/
theorem declareUsing_extends (st : State) (n : String) (named : List (EventId × Lookup.Kind)) :
    Extends (st.declareUsing n named) st := by
  unfold State.declareUsing
  generalize st.innermost.id = here
  induction named generalizing st with
  | nil => exact extends_refl st
  | cons x xs ih =>
    simp only [List.foldl_cons]
    exact extends_trans (ih _) (add_extends _ _)

theorem introduceNamespace_inline_extends (st : State) (n : String) (i : Bool) :
    Extends (st.introduceNamespace n i).1 st := by
  unfold State.introduceNamespace
  generalize st.namespaces.declare (.named st.innermost.id n) = r
  obtain ⟨t, ns⟩ := r
  cases i
  · exact ⟨[_, _], rfl⟩
  · exact ⟨[_, _, _], rfl⟩

theorem introduceUnnamed_extends (st : State) (i : Bool) : Extends (st.introduceUnnamed i).1 st := by
  unfold State.introduceUnnamed
  generalize st.namespaces.declare (.unnamed st.innermost.id) = r
  obtain ⟨t, ns⟩ := r
  exact ⟨[_, _], rfl⟩

end LookupProps

/-! ### Using-declarators (S26) -/

namespace LookupProps
open Cxx Cxx.Lookup Cxx.Query

/-- The read of the declarations of a name in a scope is answered by the `decl` events and the
`usingDecl` events that bind that name there, and by no other event: a using-declarator is a declaration
of the scope it inhabits ([basic.scope.pdecl]/4), so `classify_reuse` covers the lookups that find one,
with no new read. -/
theorem names_matches (s : ScopeId) (n : String) (e : Event) :
    (Read.names s n).matches e = true ↔
      (∃ k, e = .decl s n k) ∨ (∃ k t, e = .usingDecl s n k t) := by
  cases e <;> simp [Read.matches]
  · constructor
    · rintro ⟨rfl, rfl⟩; simp
    · rintro ⟨rfl, rfl, -⟩; simp
  · constructor
    · rintro ⟨rfl, rfl⟩; simp
    · rintro ⟨rfl, rfl, -⟩; simp

/-- A log without using-declarators. -/
def NoUsing (evs : Log) : Prop := ∀ p ∈ evs, ∀ s n k t, p.2 ≠ .usingDecl s n k t

/-- The declarations of the events `evs` that `w` considers, S25's way: no using-declarator among them. -/
def directDecls (evs : Log) (w : Want) : List (EventId × Lookup.Kind) :=
  evs.filterMap fun p => match p.2 with
    | .decl _ _ k => if w.ok k then some (p.1, k) else none
    | _ => none

/-- S25's search of a scope (`declOf` before S26): the latest declaration, with those of its kind, a type
or not. -/
def declOfS25 (evs : Log) (w : Want) : Option Found :=
  let ds := directDecls evs w
  match ds with
  | (i, k) :: _ => some { kind := k, id := some i, decls := (ds.filter (·.2.isType == k.isType)).map (·.1) }
  | [] => none

theorem dedupDecls_of_nodup : ∀ l : List (EventId × Lookup.Kind), (l.map (·.1)).Nodup → dedupDecls l = l
  | [], _ => rfl
  | x :: xs, h => by
    simp only [List.map_cons, List.nodup_cons, List.mem_map] at h
    simp only [dedupDecls, dedupDecls_of_nodup xs h.2]
    congr 1
    apply List.filter_eq_self.mpr
    intro y hy
    simp only [bne_iff_ne, ne_eq, decide_eq_true_eq]
    intro e
    exact h.1 ⟨y, hy, e⟩

theorem filterMap_ids_nodup {β : Type} (g : EventId × Event → Option (EventId × β))
    (hg : ∀ p x, g p = some x → x.1 = p.1) : ∀ evs : Log, (evs.map (·.1)).Nodup → ((evs.filterMap g).map (·.1)).Nodup
  | [], _ => by simp
  | p :: ps, h => by
    simp only [List.map_cons, List.nodup_cons] at h
    rw [List.filterMap_cons]
    cases hp : g p with
    | none => exact filterMap_ids_nodup g hg ps h.2
    | some x =>
      simp only [List.map_cons, List.nodup_cons]
      refine ⟨fun hm => ?_, filterMap_ids_nodup g hg ps h.2⟩
      obtain ⟨y, hy, hyx⟩ := List.mem_map.mp hm
      obtain ⟨q, hq, hqy⟩ := List.mem_filterMap.mp hy
      exact h.1 (List.mem_map.mpr ⟨q, hq, by rw [← hg q y hqy, hyx, hg p x hp]⟩)

theorem directDecls_ids (evs : Log) (w : Want) (h : (evs.map (·.1)).Nodup) : ((directDecls evs w).map (·.1)).Nodup :=
  filterMap_ids_nodup _ (fun p x hx => by
    split at hx
    · split at hx
      · cases hx; rfl
      · cases hx
    · cases hx) evs h

/-- Without using-declarators the declarations a search considers are S25's. -/
theorem filterMap_congr_mem {α β : Type} {f g : α → Option β} :
    ∀ (l : List α), (∀ x ∈ l, f x = g x) → l.filterMap f = l.filterMap g
  | [], _ => rfl
  | x :: xs, h => by
    rw [List.filterMap_cons, List.filterMap_cons, h x List.mem_cons_self,
      filterMap_congr_mem xs (fun y hy => h y (List.mem_cons_of_mem _ hy))]

theorem declsOf_none (evs : Log) (w : Want) (r : Bool) (h : NoUsing evs) (hn : (evs.map (·.1)).Nodup) :
    declsOf evs w r = directDecls evs w := by
  unfold declsOf
  rw [← dedupDecls_of_nodup (directDecls evs w) (directDecls_ids evs w hn)]
  congr 1
  unfold directDecls
  apply filterMap_congr_mem
  intro p hp
  cases hq : p.2 with
  | usingDecl s n k t => exact absurd hq (h p hp s n k t)
  | _ => rfl

/-- [basic.lookup.general]/3, /4 without using-declarators: in a log whose events have distinct IDs (every
log `State.add` builds) and where no class or enumeration is declared after a declaration of another kind
of its name in one scope (which the parser does not accept: "a class with the name of another declaration
in its scope is not in the reference yet"), every search finds what S25's did, the same declaration and
lookup set (MODEL.md 2.3: the old behaviour as a theorem). -/
theorem declOf_none (evs : Log) (w : Want) (r : Bool) (h : NoUsing evs) (hn : (evs.map (·.1)).Nodup)
    (hcat : ∀ i k rest, directDecls evs w = (i, k) :: rest → k.isType = true → ∀ x ∈ rest, x.2.isType = true) :
    (declOf evs w r).map (fun f => (f.kind, f.id, f.decls)) = (declOfS25 evs w).map (fun f => (f.kind, f.id, f.decls)) := by
  unfold declOf declOfS25
  simp only
  rw [declsOf_none evs w r h hn]
  generalize hd : directDecls evs w = ds
  cases ds with
  | nil => simp
  | cons x rest =>
    obtain ⟨i, k⟩ := x
    cases hk : k.isType with
    | false =>
      have hany : (((i, k) :: rest).any fun x => !x.2.isType) = true := by simp [hk]
      simp only [hany, ↓reduceIte, List.filter_cons, hk, Bool.not_false, beq_self_eq_true, Option.map_some]
      congr 2
    | true =>
      have hall := hcat i k rest hd hk
      have hany : (((i, k) :: rest).any fun x => !x.2.isType) = false := by
        apply List.any_eq_false.mpr
        intro x hx
        simp only [List.mem_cons] at hx
        rcases hx with rfl | hx
        · simp [hk]
        · simp [hall x hx]
      simp only [hany, Bool.false_eq_true, ↓reduceIte, List.filter_cons, hk, beq_self_eq_true, Option.map_some]
      rw [List.filter_eq_self.mpr (fun x hx => by simp [hall x hx])]

/-- And no declaration is found through a using-declarator for the [namespace.udecl]/10 checks. -/
theorem usingTargets_none (evs : Log) (h : NoUsing evs) : usingTargets evs = [] := by
  unfold usingTargets
  generalize hl : List.filterMap _ evs = l
  have : l = [] := by
    rw [← hl]
    apply List.filterMap_eq_nil_iff.mpr
    intro p hp
    cases hq : p.2 with
    | usingDecl s n k t => exact absurd hq (h p hp s n k t)
    | _ => rfl
  rw [this]; rfl

theorem dedupDecls_sub : ∀ (l : List (EventId × Lookup.Kind)) (y : EventId × Lookup.Kind), y ∈ dedupDecls l → y ∈ l
  | [], _, h => by simp [dedupDecls] at h
  | x :: xs, y, h => by
    simp only [dedupDecls, List.mem_cons, List.mem_filter] at h
    rcases h with h | ⟨h, -⟩
    · exact h ▸ List.mem_cons_self
    · exact List.mem_cons_of_mem _ (dedupDecls_sub xs y h)

/-- Where a declaration a search finds comes from: the event of a declaration of the scope, or a
using-declarator of the scope that names it ([basic.lookup.general]/3: replaced by it). -/
theorem declsOf_origin (evs : Log) (w : Want) (r : Bool) (x : EventId × Lookup.Kind) (hx : x ∈ declsOf evs w r) :
    (∃ p ∈ evs, p.1 = x.1 ∧ ∃ s n, p.2 = .decl s n x.2) ∨ (∃ p ∈ evs, ∃ s n, p.2 = .usingDecl s n x.2 x.1) := by
  have hx' := dedupDecls_sub _ _ hx
  obtain ⟨p, hp, hpx⟩ := List.mem_filterMap.mp hx'
  revert hpx
  cases hq : p.2 with
  | decl s n k =>
    simp only
    split
    · rintro ⟨⟩; exact .inl ⟨p, hp, rfl, s, n, hq⟩
    · simp
  | usingDecl s n k t =>
    simp only
    split
    · rintro ⟨⟩; exact .inr ⟨p, hp, s, n, hq⟩
    · simp
  | _ => simp

/-- Removing repeated declarations keeps one of each: one with the same event. -/
theorem dedupDecls_covers : ∀ (l : List (EventId × Lookup.Kind)) (x : EventId × Lookup.Kind), x ∈ l → ∃ y ∈ dedupDecls l, y.1 = x.1
  | [], _, h => by simp at h
  | z :: zs, x, h => by
    simp only [List.mem_cons] at h
    rcases h with h | h
    · exact ⟨z, by simp [dedupDecls], by rw [h]⟩
    · by_cases e : x.1 = z.1
      · exact ⟨z, by simp [dedupDecls], e.symm⟩
      · obtain ⟨y, hy, hyx⟩ := dedupDecls_covers zs x h
        refine ⟨y, ?_, hyx⟩
        simp only [dedupDecls, List.mem_cons, List.mem_filter]
        exact .inr ⟨hy, by rw [hyx]; simpa using e⟩

/-- A using-declarator of a scope is replaced by the declaration it names: a search of the scope that
considers its kind finds that declaration ([basic.lookup.general]/3), not the using-declarator's event. -/
theorem declsOf_using (evs : Log) (w : Want) (p : EventId × Event) (hp : p ∈ evs) (s : ScopeId) (n : String)
    (k : Lookup.Kind) (t : EventId) (he : p.2 = .usingDecl s n k t) (hw : w.ok k = true) :
    ∃ y ∈ declsOf evs w true, y.1 = t := by
  have hm : (t, k) ∈ evs.filterMap (fun p => match p.2 with
      | .decl _ _ k => if w.ok k then some (p.1, k) else none
      | .usingDecl _ _ k t => if true && w.ok k then some (t, k) else none
      | _ => none) := List.mem_filterMap.mpr ⟨p, hp, by rw [he]; simp [hw]⟩
  exact dedupDecls_covers _ _ hm

/-- Every using-declarator of the log names the event of a declaration that is not a using-declarator,
as `Parse.usingDeclaration` commits them: the declarations it names are what a search found, replaced
already (`declsOf_not_using`). -/
def NamesDecls (log : Log) : Prop :=
  ∀ p ∈ log, ∀ s n k t, p.2 = .usingDecl s n k t → ∀ q ∈ log, q.1 = t → ∀ s' n' k' t', q.2 ≠ .usingDecl s' n' k' t'

theorem eq_of_ids {p q : EventId × Event} : ∀ {log : Log}, (log.map (·.1)).Nodup → p ∈ log → q ∈ log → p.1 = q.1 → p = q
  | [], _, hp, _, _ => by simp at hp
  | x :: xs, hn, hp, hq, he => by
    simp only [List.map_cons, List.nodup_cons] at hn
    simp only [List.mem_cons] at hp hq
    rcases hp with rfl | hp <;> rcases hq with rfl | hq
    · rfl
    · exact absurd (List.mem_map.mpr ⟨q, hq, he.symm⟩) hn.1
    · exact absurd (List.mem_map.mpr ⟨p, hp, he⟩) hn.1
    · exact eq_of_ids hn.2 hp hq he

/-- Replacement is idempotent ([basic.lookup.general]/3): in a log whose events have distinct IDs and whose
using-declarators name declarations that are not using-declarators, no declaration a search finds, in any
read's answer, is a using-declarator; so a using-declarator named by another (`using N::x;` where `N` has
`using M::x;`) names what that one names, and the declarations it commits are again of that kind
(`namesDecls_add`). -/
theorem declsOf_not_using (log : Log) (hn : (log.map (·.1)).Nodup) (hl : NamesDecls log) (r : Read) (w : Want)
    (rep : Bool) (x : EventId × Lookup.Kind) (hx : x ∈ declsOf (answer log r) w rep) :
    ∀ q ∈ log, q.1 = x.1 → ∀ s n k t, q.2 ≠ .usingDecl s n k t := by
  intro q hq hqx
  have sub : ∀ p ∈ answer log r, p ∈ log := fun p hp => (List.mem_filter.mp hp).1
  rcases declsOf_origin _ w rep x hx with ⟨p, hp, hpx, s, n, hd⟩ | ⟨p, hp, s, n, hu⟩
  · have := eq_of_ids hn (sub p hp) hq (hpx.trans hqx.symm)
    subst this
    intro s' n' k' t' h
    rw [hd] at h
    cases h
  · exact hl p (sub p hp) s n x.2 x.1 hu q hq hqx

/-- Committing a using-declarator that names an earlier declaration of the log that is not a
using-declarator keeps the property, when every using-declarator of the log names an earlier event. -/
theorem namesDecls_add (st : State) (s : ScopeId) (n : String) (k : Lookup.Kind) (t : EventId) (hl : NamesDecls st.log)
    (ht : ∀ q ∈ st.log, q.1 = t → ∀ s' n' k' t', q.2 ≠ .usingDecl s' n' k' t')
    (hnew : t.val < st.len) (hearlier : ∀ p ∈ st.log, ∀ s n k t, p.2 = .usingDecl s n k t → t.val < st.len) :
    NamesDecls (st.add (.usingDecl s n k t)).log := by
  intro p hp s1 n1 k1 t1 he q hq hqt
  simp only [State.add, List.mem_cons] at hp hq
  rcases hp with rfl | hp
  · simp only [Event.usingDecl.injEq] at he
    obtain ⟨-, -, -, rfl⟩ := he
    rcases hq with rfl | hq
    · simp only at hqt
      rw [← hqt] at hnew
      exact absurd hnew (Nat.lt_irrefl _)
    · exact ht q hq hqt
  · rcases hq with rfl | hq
    · have h1 := hearlier p hp s1 n1 k1 t1 he
      simp only at hqt
      rw [← hqt] at h1
      exact absurd h1 (Nat.lt_irrefl _)
    · exact hl p hp s1 n1 k1 t1 he q hq hqt

/-! ### A class or an enumeration beside other declarations of its name (S31) -/

/-- S30's lookup set in a class scope: the members of the name of the latest one's kind. -/
def memberSetS30 (ms : List Member) : List EventId :=
  match ms with
  | m :: _ => (ms.filter (·.kind.isType == m.kind.isType)).map (·.id)
  | [] => []

/-- S30's home: the declarations of the latest one's kind a using-declarator gives. -/
def homeOfS30 (x : ClassId) (ms : List Member) : Home :=
  match ms with
  | m :: _ => (x, (ms.filter (·.kind.isType == m.kind.isType)).filterMap fun m => if m.viaUsing then some (m.id, m.access) else none)
  | [] => (x, [])

/-- The members of a name are of one kind, all types or all non-types. -/
def OneKind (ms : List Member) : Prop := ∀ a ∈ ms, ∀ b ∈ ms, a.kind.isType = b.kind.isType

/-- With members of one kind, [basic.lookup.general]/4 discards none. -/
theorem keptMembers_same (ms : List Member) (h : OneKind ms) : keptMembers ms = ms := by
  unfold keptMembers
  split
  · rename_i hn
    obtain ⟨a, ha, hat⟩ := List.any_eq_true.mp hn
    rw [List.filter_eq_self]
    intro b hb
    have := h a ha b hb
    simp only [Bool.not_eq_true'] at hat ⊢
    rw [← this]; exact hat
  · rfl

/-- And a filter by the kind of a member keeps all of them. -/
theorem filter_kind_self (ms : List Member) (m : Member) (hm : m ∈ ms) (h : OneKind ms) :
    ms.filter (·.kind.isType == m.kind.isType) = ms := by
  rw [List.filter_eq_self]
  intro b hb
  simp [h b hb m hm]

/-- So the lookup set is S30's. -/
theorem memberSet_same (ms : List Member) (h : OneKind ms) : memberSet ms = memberSetS30 ms := by
  unfold memberSet memberSetS30
  rw [keptMembers_same ms h]
  cases ms with
  | nil => rfl
  | cons m rest => simp only; rw [filter_kind_self _ m (List.mem_cons_self ..) h]

/-- And so is its home. -/
theorem homeOf_same (x : ClassId) (ms : List Member) (h : OneKind ms) : homeOf x ms = homeOfS30 x ms := by
  unfold homeOf homeOfS30
  rw [keptMembers_same ms h]
  cases ms with
  | nil => rfl
  | cons m rest => simp only; rw [filter_kind_self _ m (List.mem_cons_self ..) h]


/-- (S31) The innermost lookup in a class scope where the class's own members of the name are of one kind
(no class or enumeration hidden there) finds what S30's did: the latest of them, the lookup set and home of
its kind ([basic.scope.scope]/4); the hidden declarations it also reports (`Found.named`) are new. -/
theorem inScope_class_same (s : Read → Log) (sc : Scope) (c : ClassId) (n : String) (hr : sc.region = .cls c)
    (hd : declOf (s (.names sc.id n)) .all false = none)
    (h : OneKind ((membersOf (s (.member c n))).filter (!·.viaUsing))) :
    ((run s (inScope sc n)).1.map fun f => (f.kind, f.id, f.decls, f.homes)) =
      (((membersOf (s (.member c n))).filter (!·.viaUsing)).head?.map fun m =>
        (m.kind, some m.id, memberSetS30 ((membersOf (s (.member c n))).filter (!·.viaUsing)),
         [homeOfS30 c ((membersOf (s (.member c n))).filter (!·.viaUsing))])) := by
  unfold inScope
  simp only [run_bind, ask, run, hd, hr, run_pure]
  generalize (membersOf (s (.member c n))).filter (!·.viaUsing) = own at h ⊢
  rw [keptMembers_same own h, memberSet_same own h, homeOf_same c own h]
  cases own <;> rfl


/-! ### Using-enum-declarations (S35) -/

/-- The read of the declarations of scope `s` is answered by the `decl` events that bind a name in `s`, and by
no other event: for an enumeration scope, its enumerators ([basic.scope.enum]/1). So `classify_reuse` covers
the lookup of an enumeration's enumerators, and a declaration invalidates exactly the classifications that
read the declarations of its scope. -/
theorem declsIn_matches (s : ScopeId) (e : Event) :
    (Read.declsIn s).matches e = true ↔ ∃ n k, e = .decl s n k := by
  cases e <;> simp [Read.matches]
  constructor
  · rintro rfl; simp
  · rintro ⟨rfl, -⟩; rfl

/-- The lookup of the enumerators of the enumeration whose scope is `s` makes one read, `declsIn s`, and
reads neither σ nor α. -/
theorem enumerators_reads (cx : Ctx) (s : ScopeId) (n : String) (h : cx.lookup = .enumerators s) :
    (classifyTraced cx n).2 = [.declsIn s] := by
  simp [classifyTraced, runTraced, Ctx.qctx, h, classifyQ, trace, ask, bind, Query.bind, pure]

/-- What the lookup of the enumerators gives: the `decl` events of the scope `s` in the log, each with its
name, in the order of the log (the order of the enumerator-list, MODEL.md 2.1), and nothing else. -/
theorem enumerators_found (cx : Ctx) (s : ScopeId) (n : String) (h : cx.lookup = .enumerators s) :
    (classify cx n).enumerators =
      ((cx.st.log.filter fun p => (Read.declsIn s).matches p.2).filterMap fun p => match p.2 with
        | .decl _ m _ => some (p.1, m)
        | _ => none).reverse := by
  unfold classify Ctx.qctx
  rw [h]
  rfl

/-- So an enumerator the lookup gives is a declaration of the scope `s` in the log, with its name. -/
theorem enumerators_mem (cx : Ctx) (s : ScopeId) (n : String) (h : cx.lookup = .enumerators s)
    (i : EventId) (m : String) (hm : (i, m) ∈ (classify cx n).enumerators) :
    ∃ k, (i, Event.decl s m k) ∈ cx.st.log := by
  rw [enumerators_found cx s n h, List.mem_reverse, List.mem_filterMap] at hm
  obtain ⟨⟨j, e⟩, hp, he⟩ := hm
  rw [List.mem_filter] at hp
  obtain ⟨n', k, rfl⟩ := (declsIn_matches s e).mp hp.2
  simp only [Option.some.injEq, Prod.mk.injEq] at he
  obtain ⟨rfl, rfl⟩ := he
  exact ⟨k, hp.1⟩

/-- Conversely, every declaration of the scope `s` in the log is among them. -/
theorem enumerators_complete (cx : Ctx) (s : ScopeId) (n : String) (h : cx.lookup = .enumerators s)
    (i : EventId) (m : String) (k : Lookup.Kind) (hm : (i, Event.decl s m k) ∈ cx.st.log) :
    (i, m) ∈ (classify cx n).enumerators := by
  rw [enumerators_found cx s n h, List.mem_reverse, List.mem_filterMap]
  exact ⟨(i, .decl s m k), List.mem_filter.mpr ⟨hm, (declsIn_matches s _).mpr ⟨m, k, rfl⟩⟩, rfl⟩

/-- A search of a scope whose events of the name are using-declarators only (those a using-enum-declaration
commits, S35) gives the declarations they name ([basic.lookup.general]/3), each once: the enumerators. -/
theorem declsOf_usings_only (evs : Log) (w : Want)
    (h : ∀ p ∈ evs, ∃ s n k t, p.2 = .usingDecl s n k t) :
    declsOf evs w true = dedupDecls (evs.filterMap fun p => match p.2 with
      | .usingDecl _ _ k t => if w.ok k then some (t, k) else none
      | _ => none) := by
  unfold declsOf
  congr 1
  apply filterMap_congr_mem
  intro p hp
  obtain ⟨s, n, k, t, he⟩ := h p hp
  simp [he]

end LookupProps
