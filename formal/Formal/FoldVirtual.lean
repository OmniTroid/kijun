import Cxx.Sema.Elab
/-! A folded block variable with static storage duration whose constant value points into a virtual base class
subobject (S47; MODEL.md 9.2; `Elab.glvAt`, `vbaseSteps`, `baseChain`, `Env.litOfVal` in `Cxx/Sema/Elab.lean`).

- `glvAt_old`: where S46's `glvAt` (`Old.glvAt`, its definition copied) gave an expression, the new one gives the same,
  so every folded initializer accepted before S47 elaborates to the same tree.
- `glvAt_nil`, `baseChain_nil`: the base cases. -/
namespace Cxx
namespace Elab

namespace Old
/-- S46's `glvAt`, through members and non-virtual bases only. -/
def glvAt (L : Layouts) : Ty → List Nat → TExpr → Option TExpr
  | _, [], x => some x
  | .array c et n, k :: rest, x => glvAt L et rest (.deref (.index et false (.decay (.array c et n) x) (.intLit .long (Int.ofNat k))))
  | .classT c, k :: rest, x => do
    let cl ← L.cls? c
    let mt ← cl.members[k]?
    glvAt L mt rest (.member c k x)
  | _, _ :: _, _ => none
end Old

theorem glvAt_old (L : Layouts) : ∀ (p : List Nat) (t : Ty) (x e : TExpr),
    Old.glvAt L t p x = some e → glvAt L t p x = some e := by
  intro p
  induction p with
  | nil => intro t x e h; cases t <;> simpa [Old.glvAt, glvAt] using h
  | cons k rest ih =>
    intro t x e h
    cases t with
    | array n et b => simp only [Old.glvAt] at h; simp only [glvAt]; exact ih _ _ _ h
    | classT c =>
      simp only [Old.glvAt] at h
      simp only [glvAt]
      cases hc : L.cls? c with
      | none => simp [hc] at h
      | some cl =>
        cases hm : cl.members[k]? with
        | none => simp [hc, hm] at h
        | some mt =>
          simp [hc, hm] at h ⊢
          exact ih _ _ _ h
    | _ => simp [Old.glvAt] at h

theorem glvAt_nil (L : Layouts) (t : Ty) (x : TExpr) : glvAt L t [] x = some x := by
  cases t <;> rfl

theorem baseChain_nil (L : Layouts) (c : Lookup.ClassId) (x : TExpr) : baseChain L c [] x = x := rfl

end Elab
end Cxx
