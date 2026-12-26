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
  monotone), and `after` keeps the inner log. -/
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

/-- A qualified lookup in a namespace ([namespace.qual]/1) reads only the declarations of the name
in the scope of the namespace it names. -/
theorem inNs_reads (cx : Ctx) (s : ScopeId) (p : Bool) (n : String) (h : cx.lookup = .inNs s p) :
    (classifyTraced cx n).2 = [.names s n] := by
  simp [classifyTraced, runTraced, Ctx.qctx, h, classifyQ, trace, ask, bind, Query.bind, pure]

/-- So does the search of an associated namespace that argument-dependent lookup makes
([basic.lookup.argdep]/4). -/
theorem fnsIn_reads (cx : Ctx) (s : ScopeId) (n : String) (h : cx.lookup = .fnsIn s) :
    (classifyTraced cx n).2 = [.names s n] := by
  simp [classifyTraced, runTraced, Ctx.qctx, h, classifyQ, trace, ask, bind, Query.bind, pure]

/-- Hence its answer is unchanged by every event that does not declare the name in that scope
(`classify_reuse` with the one read). -/
theorem inNs_reuse (cx cx' : Ctx) (s : ScopeId) (p : Bool) (n : String) (ext : Log)
    (h : cx.lookup = .inNs s p) (hlog : cx'.st.log = ext ++ cx.st.log) (hcx : cx'.qctx = cx.qctx)
    (hnone : ∀ q ∈ ext, (Read.names s n).matches q.2 = false) :
    classify cx' n = classify cx n :=
  classify_reuse cx cx' n ext hlog hcx fun q hq r hr => by
    rw [inNs_reads cx s p n h] at hr
    simp only [List.mem_singleton] at hr
    subst hr
    exact hnone q hq

end LookupProps
