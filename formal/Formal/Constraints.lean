/-! MODEL.md section 8, Lemma C1: subsumption is entailment between monotone formulas. -/
namespace Constraints

inductive K (A : Type) where
  | atom : A → K A
  | and : K A → K A → K A
  | or : K A → K A → K A

variable {A : Type}

def eval (v : A → Prop) : K A → Prop
  | .atom a => v a
  | .and p q => eval v p ∧ eval v q
  | .or p q => eval v p ∨ eval v q

/-- Disjunctive normal form: a list of conjunctive clauses. -/
def dnf : K A → List (List A)
  | .atom a => [[a]]
  | .or p q => dnf p ++ dnf q
  | .and p q => (dnf p).flatMap (fun c => (dnf q).map (fun d => c ++ d))

/-- Conjunctive normal form: a list of disjunctive clauses. -/
def cnf : K A → List (List A)
  | .atom a => [[a]]
  | .and p q => cnf p ++ cnf q
  | .or p q => (cnf p).flatMap (fun c => (cnf q).map (fun d => c ++ d))

theorem eval_dnf (v : A → Prop) (p : K A) :
    eval v p ↔ ∃ c ∈ dnf p, ∀ a ∈ c, v a := by
  induction p with
  | atom a => simp [eval, dnf]
  | or p q ihp ihq =>
    simp only [eval, dnf, ihp, ihq, List.mem_append]
    constructor
    · rintro (⟨c, hc, h⟩ | ⟨c, hc, h⟩)
      · exact ⟨c, Or.inl hc, h⟩
      · exact ⟨c, Or.inr hc, h⟩
    · rintro ⟨c, hc | hc, h⟩
      · exact Or.inl ⟨c, hc, h⟩
      · exact Or.inr ⟨c, hc, h⟩
  | and p q ihp ihq =>
    simp only [eval, dnf, ihp, ihq, List.mem_flatMap, List.mem_map]
    constructor
    · rintro ⟨⟨c, hc, h⟩, ⟨d, hd, h'⟩⟩
      refine ⟨c ++ d, ⟨c, hc, d, hd, rfl⟩, ?_⟩
      intro a ha
      rcases List.mem_append.mp ha with ha | ha
      · exact h a ha
      · exact h' a ha
    · rintro ⟨_, ⟨c, hc, d, hd, rfl⟩, h⟩
      exact ⟨⟨c, hc, fun a ha => h a (List.mem_append.mpr (Or.inl ha))⟩,
             ⟨d, hd, fun a ha => h a (List.mem_append.mpr (Or.inr ha))⟩⟩

theorem eval_cnf (v : A → Prop) (p : K A) :
    eval v p ↔ ∀ c ∈ cnf p, ∃ a ∈ c, v a := by
  induction p with
  | atom a => simp [eval, cnf]
  | and p q ihp ihq =>
    simp only [eval, cnf, ihp, ihq, List.mem_append]
    constructor
    · rintro ⟨h, h'⟩ c (hc | hc)
      · exact h c hc
      · exact h' c hc
    · intro h
      exact ⟨fun c hc => h c (Or.inl hc), fun c hc => h c (Or.inr hc)⟩
  | or p q ihp ihq =>
    simp only [eval, cnf, ihp, ihq, List.mem_flatMap, List.mem_map]
    constructor
    · rintro (h | h) _ ⟨c, hc, d, hd, rfl⟩
      · obtain ⟨a, ha, hv⟩ := h c hc
        exact ⟨a, List.mem_append.mpr (Or.inl ha), hv⟩
      · obtain ⟨a, ha, hv⟩ := h d hd
        exact ⟨a, List.mem_append.mpr (Or.inr ha), hv⟩
    · intro h
      by_cases hp : ∀ c ∈ cnf p, ∃ a ∈ c, v a
      · exact Or.inl hp
      · right
        intro d hd
        have ⟨c, hc⟩ := Classical.not_forall.mp hp
        have ⟨hc1, hc2⟩ := Classical.not_imp.mp hc
        obtain ⟨a, ha, hv⟩ := h (c ++ d) ⟨c, hc1, d, hd, rfl⟩
        rcases List.mem_append.mp ha with ha | ha
        · exact absurd ⟨a, ha, hv⟩ hc2
        · exact ⟨a, ha, hv⟩

/-- [temp.constr.order]/1, with `le` the relation on clause elements. -/
def Subsumes (le : A → A → Prop) (P Q : K A) : Prop :=
  ∀ Pi ∈ dnf P, ∀ Qj ∈ cnf Q, ∃ a ∈ Pi, ∃ b ∈ Qj, le a b

/-- Entailment over valuations that respect `le`. -/
def Entails (le : A → A → Prop) (P Q : K A) : Prop :=
  ∀ v : A → Prop, (∀ a b, le a b → v a → v b) → eval v P → eval v Q

/-- C1. -/
theorem subsumes_iff_entails (le : A → A → Prop)
    (refl : ∀ a, le a a) (trans : ∀ a b c, le a b → le b c → le a c) (P Q : K A) :
    Subsumes le P Q ↔ Entails le P Q := by
  constructor
  · intro h v hv hP
    obtain ⟨Pi, hPi, hall⟩ := (eval_dnf v P).mp hP
    refine (eval_cnf v Q).mpr ?_
    intro Qj hQj
    obtain ⟨a, ha, b, hb, hab⟩ := h Pi hPi Qj hQj
    exact ⟨b, hb, hv a b hab (hall a ha)⟩
  · intro h Pi hPi Qj hQj
    have hQ := h (fun x => ∃ a ∈ Pi, le a x)
      (fun a b hab ⟨c, hc, hca⟩ => ⟨c, hc, trans c a b hca hab⟩)
      ((eval_dnf _ P).mpr ⟨Pi, hPi, fun a ha => ⟨a, ha, refl a⟩⟩)
    obtain ⟨b, hb, a, ha, hab⟩ := (eval_cnf _ Q).mp hQ Qj hQj
    exact ⟨a, ha, b, hb, hab⟩

/-- Subsumption is a preorder. -/
theorem subsumes_refl (le : A → A → Prop) (refl : ∀ a, le a a)
    (trans : ∀ a b c, le a b → le b c → le a c) (P : K A) : Subsumes le P P :=
  (subsumes_iff_entails le refl trans P P).mpr (fun _ _ h => h)

theorem subsumes_trans (le : A → A → Prop) (refl : ∀ a, le a a)
    (trans : ∀ a b c, le a b → le b c → le a c) (P Q R : K A)
    (h1 : Subsumes le P Q) (h2 : Subsumes le Q R) : Subsumes le P R :=
  (subsumes_iff_entails le refl trans P R).mpr (fun v hv hP =>
    (subsumes_iff_entails le refl trans Q R).mp h2 v hv
      ((subsumes_iff_entails le refl trans P Q).mp h1 v hv hP))

/-- It is not antisymmetric: `a ∧ b` and `b ∧ a` subsume each other. -/
theorem subsumes_not_antisymm :
    ∃ P Q : K Bool, P ≠ Q ∧ Subsumes (· = ·) P Q ∧ Subsumes (· = ·) Q P := by
  refine ⟨.and (.atom true) (.atom false), .and (.atom false) (.atom true), by simp, ?_, ?_⟩ <;>
  · intro Pi hPi Qj hQj
    simp [dnf, cnf] at hPi hQj
    subst hPi
    rcases hQj with h | h <;> subst h <;> simp

end Constraints
