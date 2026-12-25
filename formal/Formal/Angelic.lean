/-! MODEL.md section 9.4, Lemma A1 (no false reports). -/
namespace Angelic

variable {G : Type}

/-- Keep the candidates under which every operation so far is defined. -/
def narrow (K : List G) (ops : List (G → Bool)) : List G :=
  K.filter (fun g => ops.all (fun o => o g))

/-- A1: if the initial candidates include every choice that keeps the whole execution
defined, an empty candidate set means no such choice exists. -/
theorem no_false_report (ok : G → Prop) (K0 : List G) (ops : List (G → Bool))
    (hK : ∀ g, ok g → g ∈ K0)
    (hok : ∀ g, ok g → ∀ o ∈ ops, o g = true)
    (hempty : narrow K0 ops = []) : ¬ ∃ g, ok g := by
  intro ⟨g, hg⟩
  have hmem : g ∈ narrow K0 ops := by
    simp only [narrow, List.mem_filter, List.all_eq_true]
    exact ⟨hK g hg, hok g hg⟩
  rw [hempty] at hmem
  exact absurd hmem (List.not_mem_nil)

end Angelic
