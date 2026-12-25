import Cxx.Query
/-! MODEL.md section 5, Lemma Q1 (tracked reuse), for the query type the reference's queries are
written in (`Cxx/Query.lean`). -/
namespace Reuse
open Cxx.Query

variable {R V β : Type}

/-- Every recorded read is answered as the state answers it. -/
theorem trace_answers (s : R → V) (q : Query R V β) : ∀ p ∈ trace s q, p.2 = s p.1 := by
  induction q with
  | ret b => intro p hp; simp [trace] at hp
  | read r k ih =>
    intro p hp
    simp only [trace, List.mem_cons] at hp
    rcases hp with h | h
    · subst h; rfl
    · exact ih (s r) p h

/-- Q1: if every recorded read has the same answer in `s'`, the result is the same. -/
theorem tracked_reuse (s s' : R → V) (q : Query R V β)
    (h : ∀ p ∈ trace s q, s' p.1 = p.2) : run s' q = run s q := by
  induction q with
  | ret b => rfl
  | read r k ih =>
    have hr : s' r = s r := h (r, s r) (by simp [trace])
    simp only [run, hr]
    exact ih (s r) (fun p hp => h p (by simp [trace, hp]))

/-- Q1 stated with the reads alone: a state that answers each read the query made as `s` does
gives the same result. -/
theorem reuse_of_reads (s s' : R → V) (q : Query R V β)
    (h : ∀ r ∈ (trace s q).map (·.1), s' r = s r) : run s' q = run s q :=
  tracked_reuse s s' q fun p hp => by
    rw [trace_answers s q p hp]
    exact h p.1 (List.mem_map.mpr ⟨p, hp, rfl⟩)

/-- The reads are the same in a state that answers them the same: the trace too depends only on
what it recorded. -/
theorem trace_reuse (s s' : R → V) (q : Query R V β)
    (h : ∀ p ∈ trace s q, s' p.1 = p.2) : trace s' q = trace s q := by
  induction q with
  | ret b => rfl
  | read r k ih =>
    have hr : s' r = s r := h (r, s r) (by simp [trace])
    simp only [trace, hr]
    congr 1
    exact ih (s r) (fun p hp => h p (by simp [trace, hp]))

end Reuse
