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
  searches each scope at most once ([namespace.qual]/1, /3). -/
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
theorem searchAll_done (sa : Read → Log) (n : String) (w : Want) :
    ∀ (xs : List ScopeId) (done : List (ScopeId × Option Found)), (done.map (·.1)).Nodup →
      ((run sa (searchAll n w xs done)).2.map (·.1)).Nodup := by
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
      have hd := searchAll_done sa n w (run sa (inlineSet 1000 [x] [x])) q.done hq.2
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
