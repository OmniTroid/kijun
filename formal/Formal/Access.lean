import Cxx.Sema.Access
/-! Properties of the access rules for base classes (`Cxx.Access`, [class.access.base]). -/
namespace AccessProps
open Cxx Cxx.Access
open Cxx.Lookup (ClassId)

/-- How restrictive an access is: public 0, protected 1, private 2. -/
def rank : Access → Nat
  | .pub => 0 | .prot => 1 | .priv => 2

/-- [class.access.base]/1 (footnote): a private member of a base class is not accessible as a
member of the derived class, whatever the base-specifier. -/
theorem inherit_private (spec : Access) : inherit (some .priv) spec = none := by
  cases spec <;> rfl

theorem inherit_none (spec : Access) : inherit none spec = none := by
  cases spec <;> rfl

/-- Inheritance never makes a member more accessible than it was in the base class, nor than the
base-specifier allows ([class.access.base]/1). -/
theorem inherit_rank (a spec b : Access) (h : inherit (some a) spec = some b) :
    rank a ≤ rank b ∧ rank spec ≤ rank b := by
  cases a <;> cases spec <;> cases b <;> simp [inherit, rank] at h ⊢

/-- Through a public base-specifier a member keeps its access ([class.access.base]/1). -/
theorem inherit_public (a : Access) (h : a ≠ .priv) : inherit (some a) .pub = some a := by
  cases a <;> simp_all [inherit]

/-- A member is a member of the class that declares it with its declared access. -/
theorem memberAs_decl (v : View) (decl : ClassId) (acc : Access) (fuel : Nat) :
    v.memberAs decl acc (fuel + 1) decl = some acc := by
  simp [View.memberAs]

/-- The greater of two accesses is one of them. -/
theorem more_cases (a b : Option Access) : more a b = a ∨ more a b = b := by
  rcases a with _ | ⟨_ | _ | _⟩ <;> rcases b with _ | ⟨_ | _ | _⟩ <;> simp [more]

/-- The access of the path that gives most access is the access of one of the paths
([class.paths]/1). -/
theorem best_mem : ∀ (as : List (Option Access)) (b : Access), best as = some b → some b ∈ as
  | [], _, h => by simp [best] at h
  | x :: xs, b, h => by
    have hb : best (x :: xs) = more x (best xs) := rfl
    rw [hb] at h
    rcases more_cases x (best xs) with e | e
    · rw [e] at h; subst h; exact List.mem_cons_self
    · rw [e] at h; exact List.mem_cons_of_mem _ (best_mem xs b h)

/-- Through any path of base classes a member is never more accessible than in the class that
declares it ([class.access.base]/1), so neither through the path that gives most access
([class.paths]/1). -/
theorem memberAs_rank (v : View) (decl : ClassId) (acc : Access) :
    ∀ (fuel : Nat) (x : ClassId) (b : Access), v.memberAs decl acc fuel x = some b → rank acc ≤ rank b
  | 0, _, _, h => by simp [View.memberAs] at h
  | fuel + 1, x, b, h => by
    unfold View.memberAs at h
    split at h
    · simp at h
      subst h
      exact Nat.le_refl _
    · have hm := best_mem _ b h
      obtain ⟨⟨bb, spec⟩, _, he⟩ := List.mem_map.mp hm
      cases hb : v.memberAs decl acc fuel bb with
      | none => simp only [hb, inherit_none] at he; cases he
      | some a =>
        simp only [hb] at he
        exact Nat.le_trans (memberAs_rank v decl acc fuel bb a hb) (inherit_rank a spec b he).1

/-- A class is accessible as a base class of itself, so the conversion of a member access to the
designating class always succeeds when that is the object's class ([class.access.base]/6). -/
theorem baseAccessible_self (v : View) (b : ClassId) (fuel : Nat) : v.baseAccessible (fuel + 1) b b = true := by
  simp [View.baseAccessible]

/-- A public member is accessible designated in the class that declares it ([class.access.base]/5). -/
theorem public_accessible (v : View) (decl : ClassId) (fuel : Nat) : v.memberAccessible decl .pub (fuel + 1) decl = true := by
  rw [View.memberAccessible]
  have h : v.memberAs decl .pub 1000 decl = some .pub := memberAs_decl v decl .pub 999
  simp [h]

/-- [class.protected]/1 adds nothing for a member that is not protected as a member of its
designating class. -/
theorem protectedOk_public (v : View) (decl n obj : ClassId) (acc : Access)
    (h : v.memberAs decl acc 1000 n ≠ some .prot) : v.protectedOk decl acc n obj = true := by
  simp [View.protectedOk, h]

end AccessProps
