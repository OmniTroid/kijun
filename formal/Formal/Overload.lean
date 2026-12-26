import Cxx.Sema.Overload
/-! MODEL.md section 7: Lemma O1 (asymmetry), Fact O2 (no transitivity), Lemma O3 (tournament),
the last of the reference's own tournament `Cxx.Overload.best`, and its premise for the reference's
comparison of functions (`Cxx.Overload.betterFunction`). -/
namespace Overload
open Cxx.Overload (step best)

variable {α : Type}

/-- The tie-breaker ladder read lexicographically. -/
def Better (nw : α → α → Prop) (r : Nat → α → α → Prop) (F G : α) : Prop :=
  nw F G ∧ ∃ k, r k F G ∧ ∀ j, j < k → ¬ r j F G ∧ ¬ r j G F

/-- O1: if no rule can favour both of two mutually not-worse candidates, `Better` is asymmetric. -/
theorem better_asymm (nw : α → α → Prop) (r : Nat → α → α → Prop)
    (hr : ∀ k F G, nw F G → nw G F → r k F G → r k G F → False)
    {F G : α} (h1 : Better nw r F G) (h2 : Better nw r G F) : False := by
  obtain ⟨n1, k, hk, hlt⟩ := h1
  obtain ⟨n2, k', hk', hlt'⟩ := h2
  rcases Nat.lt_trichotomy k k' with h | h | h
  · exact (hlt' k h).2 hk
  · subst h; exact hr k F G n1 n2 hk hk'
  · exact (hlt k' h).2 hk'

/-! Rule 1 of the ladder, from a per-argument comparison of conversion sequences. -/
section Rule1
variable {ι : Type} (ics : ι → α → α → Prop)

def NotWorse (F G : α) : Prop := ∀ i, ¬ ics i G F
def Rule1 (F G : α) : Prop := ∃ j, ics j F G

/-- Rule 1 satisfies the hypothesis of O1 without any assumption on `ics`. -/
theorem rule1_ok (F G : α) (_ : NotWorse ics F G) (h2 : NotWorse ics G F)
    (h : Rule1 ics F G) (_ : Rule1 ics G F) : False :=
  let ⟨j, hj⟩ := h; h2 j hj
end Rule1

/-- O2: the ladder can be cyclic even when every rule is asymmetric. -/
theorem better_not_transitive :
    ∃ (nw : Fin 3 → Fin 3 → Prop) (r : Nat → Fin 3 → Fin 3 → Prop),
      (∀ k F G, nw F G → nw G F → r k F G → r k G F → False) ∧
      Better nw r 0 1 ∧ Better nw r 1 2 ∧ Better nw r 2 0 := by
  refine ⟨fun _ _ => True, fun _ F G => G.val = (F.val + 1) % 3, ?_, ?_, ?_, ?_⟩
  · intro _ F G _ _ h1 h2
    have := F.isLt; have := G.isLt; omega
  all_goals exact ⟨trivial, 0, by decide, fun j hj => absurd hj (Nat.not_lt_zero j)⟩

/-! Tournament selection: `Cxx.Overload.step` and `Cxx.Overload.best`, which semantic analysis runs. -/
variable [DecidableEq α]

/-- `w` is in the list and beats every other element. -/
def IsBest (gt : α → α → Bool) (l : List α) (w : α) : Prop :=
  w ∈ l ∧ ∀ g ∈ l, g = w ∨ gt w g = true

omit [DecidableEq α] in
theorem fold_mem (gt : α → α → Bool) (xs : List α) (x : α) :
    xs.foldl (step gt) x ∈ x :: xs := by
  induction xs generalizing x with
  | nil => simp
  | cons y ys ih =>
    have := ih (step gt x y)
    simp only [List.foldl_cons, List.mem_cons] at this ⊢
    rcases this with h | h
    · rw [h]; unfold step; split <;> simp
    · exact Or.inr (Or.inr h)

theorem fold_best (gt : α → α → Bool) (asym : ∀ a b, gt a b = true → gt b a = false)
    (w : α) (xs : List α) (acc : α)
    (hacc : acc = w ∨ gt w acc = true)
    (hxs : ∀ g ∈ xs, g = w ∨ gt w g = true)
    (hw : acc = w ∨ w ∈ xs) : xs.foldl (step gt) acc = w := by
  induction xs generalizing acc with
  | nil =>
    rcases hw with h | h
    · simpa using h
    · exact absurd h (List.not_mem_nil)
  | cons y ys ih =>
    simp only [List.foldl_cons]
    have hy := hxs y (by simp)
    have hys : ∀ g ∈ ys, g = w ∨ gt w g = true := fun g hg => hxs g (by simp [hg])
    by_cases hyw : y = w
    · -- the best element arrives: it becomes or stays champion
      have : step gt acc y = w := by
        unfold step
        rcases hacc with h | h
        · subst h; subst hyw; split <;> rfl
        · subst hyw; simp [h]
      exact ih _ (Or.inl this) hys (Or.inl this)
    · have hgy : gt w y = true := by rcases hy with h | h; exact absurd h hyw; exact h
      have hw' : acc = w ∨ w ∈ ys := by
        rcases hw with h | h
        · exact Or.inl h
        · simp only [List.mem_cons] at h
          rcases h with h | h
          · exact absurd h.symm hyw
          · exact Or.inr h
      rcases hacc with h | h
      · have : step gt acc y = w := by
          unfold step; subst h; simp [asym _ _ hgy]
        exact ih _ (Or.inl this) hys (Or.inl this)
      · have hstep : step gt acc y = w ∨ gt w (step gt acc y) = true := by
          unfold step; split
          · exact Or.inr hgy
          · exact Or.inr h
        rcases hw' with h' | h'
        · subst h'; exact absurd h (by simp [asym _ _ h] at h ⊢)
        · exact ih _ hstep hys (Or.inr h')

/-- O3: given asymmetry only, the tournament returns exactly the best candidate. -/
theorem best_correct (gt : α → α → Bool) (asym : ∀ a b, gt a b = true → gt b a = false)
    (l : List α) (w : α) : best gt l = some w ↔ IsBest gt l w := by
  cases l with
  | nil => simp [best, IsBest]
  | cons x xs =>
    constructor
    · intro h
      simp only [best] at h
      split at h
      · rename_i hall
        injection h with h; subst h
        refine ⟨fold_mem gt xs x, ?_⟩
        intro g hg
        have := (List.all_eq_true.mp hall) g hg
        simpa using this
      · exact absurd h (by simp)
    · intro ⟨hmem, hall⟩
      have hx := hall x (by simp)
      have hfold : xs.foldl (step gt) x = w :=
        fold_best gt asym w xs x hx (fun g hg => hall g (by simp [hg]))
          (by simp only [List.mem_cons] at hmem
              rcases hmem with h | h
              · exact Or.inl h.symm
              · exact Or.inr h)
      simp only [best, hfold]
      have : ((x :: xs).all fun g => g == w || gt w g) = true := by
        rw [List.all_eq_true]; intro g hg
        rcases hall g hg with h | h <;> simp [h]
      simp [this]

omit [DecidableEq α] in
/-- The best candidate is unique. -/
theorem best_unique (gt : α → α → Bool) (asym : ∀ a b, gt a b = true → gt b a = false)
    (l : List α) (w w' : α) (h : IsBest gt l w) (h' : IsBest gt l w') : w = w' := by
  rcases h.2 w' h'.1 with e | e
  · exact e.symm
  · rcases h'.2 w h.1 with e' | e'
    · exact e'
    · rw [asym _ _ e] at e'; exact absurd e' (by simp)

/-! The premise of O3 for the reference's comparison of viable functions. -/

theorem order_flip (b w : Bool) : Cxx.Overload.order w b = (Cxx.Overload.order b w).flip := by
  cases b <;> cases w <;> rfl

/-- Comparing two conversion sequences the other way round gives the converse ([over.ics.rank]/1:
if S1 is better than S2, S2 is worse than S1). -/
theorem compare_flip (a b : Cxx.Overload.Ics) :
    Cxx.Overload.compare b a = (Cxx.Overload.compare a b).flip := by
  cases a with
  | std x =>
    cases b with
    | std y =>
      simp only [Cxx.Overload.compare, Cxx.Overload.compareScs, Bool.or_comm x.anyObject]
      split
      · rfl
      · exact order_flip _ _
    | user _ _ => rfl
    | ambiguous => rfl
  | ambiguous => cases b <;> rfl
  | user u x =>
    cases b with
    | std _ => rfl
    | ambiguous => rfl
    | user v y =>
      simp only [Cxx.Overload.compare]
      by_cases h : u = v
      · subst h; simp only [beq_self_eq_true, ite_true, Cxx.Overload.compareScs, Bool.or_comm x.anyObject]
        split
        · rfl
        · exact order_flip _ _
      · have h1 : (v == u) = false := by simp only [beq_eq_false_iff_ne]; exact fun e => h e.symm
        have h2 : (u == v) = false := by simp only [beq_eq_false_iff_ne]; exact h
        simp only [h1, h2, Bool.false_eq_true, ite_false]; rfl

theorem mem_zip_swap {β γ : Type} : ∀ {l₁ : List β} {l₂ : List γ} {a : β} {b : γ},
    (a, b) ∈ l₁.zip l₂ → (b, a) ∈ l₂.zip l₁
  | [], _, _, _, h => by simp at h
  | _ :: _, [], _, _, h => by simp at h
  | _ :: _, _ :: _, _, _, h => by
    simp only [List.zip_cons_cons, List.mem_cons, Prod.mk.injEq] at h ⊢
    rcases h with ⟨h1, h2⟩ | h
    · exact Or.inl ⟨h2, h1⟩
    · exact Or.inr (mem_zip_swap h)

/-- [over.match.best.general]/2 as the reference computes it is asymmetric, so O3 applies: the
tournament returns exactly the viable function better than all others (`best_correct`). -/
theorem betterFunction_asymm (f g : List Cxx.Overload.Ics)
    (h : Cxx.Overload.betterFunction f g = true) : Cxx.Overload.betterFunction g f = false := by
  unfold Cxx.Overload.betterFunction at h ⊢
  obtain ⟨_, hany⟩ := Bool.and_eq_true_iff.mp h
  obtain ⟨⟨a, b⟩, hm, hb⟩ := List.any_eq_true.mp hany
  have hab : Cxx.Overload.compare a b = .better := by simpa [beq_iff_eq] using hb
  have hw : Cxx.Overload.compare b a = .worse := by rw [compare_flip, hab]; rfl
  rw [Bool.and_eq_false_iff]
  left
  apply List.all_eq_false.mpr
  exact ⟨(b, a), mem_zip_swap hm, by simp [hw]⟩

/-- O3 for a call: the function semantic analysis selects among the viable ones (by their
conversion sequences `ics`) is the one better than every other, and only then is there one. -/
theorem select_correct (ics : Nat → List Cxx.Overload.Ics) (l : List Nat) (w : Nat) :
    best (fun i j => Cxx.Overload.betterFunction (ics i) (ics j)) l = some w ↔
      IsBest (fun i j => Cxx.Overload.betterFunction (ics i) (ics j)) l w :=
  best_correct _ (fun a b h => betterFunction_asymm (ics a) (ics b) h) l w

/-- A conversion sequence of `f` better than `g`'s makes `g`'s not "not worse". -/
theorem notWorse_of_better (f g : List Cxx.Overload.Ics)
    (h : Cxx.Overload.betterFunction f g = true) : Cxx.Overload.notWorse g f = false := by
  unfold Cxx.Overload.betterFunction at h
  unfold Cxx.Overload.notWorse
  obtain ⟨_, hany⟩ := Bool.and_eq_true_iff.mp h
  obtain ⟨⟨a, b⟩, hm, hb⟩ := List.any_eq_true.mp hany
  have hab : Cxx.Overload.compare a b = .better := by simpa [beq_iff_eq] using hb
  have hw : Cxx.Overload.compare b a = .worse := by rw [compare_flip, hab]; rfl
  apply List.all_eq_false.mpr
  exact ⟨(b, a), mem_zip_swap hm, by simp [hw]⟩

/-- [over.match.best.general]/2 between constructors (`betterCtor`), the tie-breaker between a
constructor of a class and one of its base class included, is asymmetric, so O3 applies to the choice of
a constructor too. -/
theorem betterCtor_asymm (f g : List Cxx.Overload.Ics × Option Cxx.Overload.CtorOrigin)
    (h : Cxx.Overload.betterCtor f g = true) : Cxx.Overload.betterCtor g f = false := by
  unfold Cxx.Overload.betterCtor at h ⊢
  rcases Bool.or_eq_true_iff.mp h with hb | ht
  · rw [betterFunction_asymm f.1 g.1 hb, notWorse_of_better f.1 g.1 hb]; rfl
  · obtain ⟨hnw, htie⟩ := Bool.and_eq_true_iff.mp ht
    have hgf : Cxx.Overload.betterFunction g.1 f.1 = false := by
      cases hc : Cxx.Overload.betterFunction g.1 f.1
      · rfl
      · rw [notWorse_of_better g.1 f.1 hc] at hnw; exact absurd hnw (by simp)
    rw [hgf, Bool.false_or]
    match hf : f.2, hg : g.2 with
    | some a, some b =>
      rw [hf, hg] at htie
      have h1 : b.height < a.height := by
        unfold Cxx.Overload.ctorTie at htie
        simp only [Bool.and_eq_true, decide_eq_true_eq] at htie
        exact htie.1.1
      have h2 : Cxx.Overload.ctorTie b a = false := by
        unfold Cxx.Overload.ctorTie
        have : ¬ a.height < b.height := Nat.lt_asymm h1
        simp [this]
      simp [h2]
    | some _, none => rw [hf, hg] at htie; simp at htie
    | none, _ => rw [hf] at htie; simp at htie

/-- O3 for the choice of a constructor: the candidate semantic analysis selects among the viable ones
(by their conversion sequences and classes, `betterCtor`) is the one better than every other. -/
theorem selectCtor_correct (ics : Nat → List Cxx.Overload.Ics × Option Cxx.Overload.CtorOrigin) (l : List Nat) (w : Nat) :
    best (fun i j => Cxx.Overload.betterCtor (ics i) (ics j)) l = some w ↔
      IsBest (fun i j => Cxx.Overload.betterCtor (ics i) (ics j)) l w :=
  best_correct _ (fun a b h => betterCtor_asymm (ics a) (ics b) h) l w

/-- Without classes of constructors (every candidate that is not a constructor), the choice is
[over.match.best.general]/2 by the conversion sequences alone. -/
theorem betterCtor_none (f g : List Cxx.Overload.Ics) :
    Cxx.Overload.betterCtor (f, none) (g, none) = Cxx.Overload.betterFunction f g := by
  simp [Cxx.Overload.betterCtor]


/-- The tie-breakers of rewritten candidates ([over.match.best.general]/2) are asymmetric. -/
theorem rewriteTie_asymm (a b : Cxx.Overload.Rewrite) (h : Cxx.Overload.rewriteTie a b = true) :
    Cxx.Overload.rewriteTie b a = false := by
  cases a with | mk ar av => cases b with | mk br bv =>
  cases ar <;> cases av <;> cases br <;> cases bv <;> simp_all [Cxx.Overload.rewriteTie]

/-- [over.match.best.general]/2 between candidates of an operator expression (`betterOperator`) is
asymmetric, so O3 applies to the choice of an operator function. -/
theorem betterOperator_asymm (f g : List Cxx.Overload.Ics × Cxx.Overload.Rewrite)
    (h : Cxx.Overload.betterOperator f g = true) : Cxx.Overload.betterOperator g f = false := by
  unfold Cxx.Overload.betterOperator at h ⊢
  rcases Bool.or_eq_true_iff.mp h with hb | ht
  · rw [betterFunction_asymm f.1 g.1 hb, notWorse_of_better f.1 g.1 hb]; rfl
  · obtain ⟨hnw, htie⟩ := Bool.and_eq_true_iff.mp ht
    have hgf : Cxx.Overload.betterFunction g.1 f.1 = false := by
      cases hc : Cxx.Overload.betterFunction g.1 f.1
      · rfl
      · rw [notWorse_of_better g.1 f.1 hc] at hnw; exact absurd hnw (by simp)
    rw [hgf, Bool.false_or, rewriteTie_asymm f.2 g.2 htie, Bool.and_false]

/-- O3 for an operator expression: the candidate semantic analysis selects (`eqOperator`) is the one better
than every other. -/
theorem selectOperator_correct (ics : Nat → List Cxx.Overload.Ics × Cxx.Overload.Rewrite) (l : List Nat) (w : Nat) :
    best (fun i j => Cxx.Overload.betterOperator (ics i) (ics j)) l = some w ↔
      IsBest (fun i j => Cxx.Overload.betterOperator (ics i) (ics j)) l w :=
  best_correct _ (fun a b h => betterOperator_asymm (ics a) (ics b) h) l w

/-- No candidate is better than itself by its conversion sequences. -/
theorem betterFunction_irrefl (f : List Cxx.Overload.Ics) : Cxx.Overload.betterFunction f f = false := by
  cases h : Cxx.Overload.betterFunction f f
  · rfl
  · have := betterFunction_asymm f f h; rw [h] at this; exact this

/-- A rewritten candidate never beats a candidate that is not rewritten with the same conversion sequences
([over.match.best.general]/2: the tie-breaker prefers the one that is not rewritten). -/
theorem rewritten_not_better (f : List Cxx.Overload.Ics) (a b : Cxx.Overload.Rewrite)
    (ha : a.rewritten = true) (hb : b.rewritten = false) :
    Cxx.Overload.betterOperator (f, a) (f, b) = false := by
  unfold Cxx.Overload.betterOperator
  rw [betterFunction_irrefl, Bool.false_or]
  simp [Cxx.Overload.rewriteTie, ha, hb]

/-- Between candidates neither of which is rewritten the choice is by the conversion sequences alone. -/
theorem betterOperator_plain (f g : List Cxx.Overload.Ics) :
    Cxx.Overload.betterOperator (f, ⟨false, false⟩) (g, ⟨false, false⟩) = Cxx.Overload.betterFunction f g := by
  simp [Cxx.Overload.betterOperator, Cxx.Overload.rewriteTie]

end Overload
