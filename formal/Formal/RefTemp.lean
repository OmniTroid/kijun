import Cxx.Eval.Machine
/-! Casts to reference types that bind a temporary, and lifetime extension by [class.temporary]/6's forms
([expr.static.cast]/5, [expr.cast]/4, [expr.type.conv]/2, [class.temporary]/6, [expr.cond]/5; MODEL.md 9.1, 9.2, 14,
S43; `Elab.extendRoots`, `Elab.boundTemp`, `Elab.bindRefWith`, `Elab.condGlvalue`, `Elab.refPrvalue` in
`Cxx/Sema/Elab.lean`).

- `extendRoots_old`: on every glvalue of the forms before S43 (member access, base class subobjects and subscripts of
  an array operand over a temporary, `oldRootTemp`, the `rootTemp` of S11 to S42), `extendRoots` finds that one
  temporary, with the next temporary ID, and puts its `TExpr.extend` where the old code put the variable of the
  temporary declared first (`w`), a const object exactly when the old code marked it one (`oldRootTempConst`), for
  the declarations' walk (`Env.extendsInTree` false; S45's owners mark const objects in the tree instead).
- `extendRoots_comma`, `extendRoots_cond_left`: the left operand of a comma stays in place before the right one's
  temporary, evaluated first ([expr.comma]/1); a glvalue conditional keeps its condition, and an operand that is no
  temporary expression stays as it was.
- `boundTemp_var`, `boundTemp_old`: a variable is no temporary expression; the old forms are.
- `bindRefWith_cast_direct`: wherever the binding of a reference variable binds directly (`RefUse.variable` with no
  temporary), the invented variable of a cast (`RefUse.cast`) binds directly to the same glvalue, so a cast that bound
  directly before S43 elaborates as before.
- `bindRefWith_cast_temp`: where the reference variable's binding materializes a temporary, the cast's is the
  full-expression's const temporary of that value.
- `condGlvalue_lvalue`, `condGlvalue_class_xvalue`, `condGlvalue_prvalue`: [expr.cond]/5's new case leaves the
  results of two lvalues (the old condition, the same type) and of class xvalues (the case before it) unchanged, and
  never applies to a prvalue.
- `refPrvalue_not_class`, `refPrvalue_glvalue`, `refPrvalue_not_const`: the const of [dcl.init.ref]/5.3's `cv1 T4`
  is added only to a class prvalue a reference to const binds.
- `constEval_load_temp`: the read of a scalar temporary created within a constant evaluation is the value of its
  prvalue ([expr.const.core]/2). -/
namespace Cxx
namespace Elab
open Lookup (TempId)

/-- The `rootTemp` of S11 to S42: the temporary of which a glvalue designates a subobject, through class member access
and subscripts of an array operand, with the way to designate the same subobject of an object in its place. -/
def oldRootTemp : TExpr → Option (Ty × TExpr × (TExpr → TExpr))
  | .temp ty v | .constObj (.temp ty v) => some (ty, v, id)
  | .member c k e => (oldRootTemp e).map fun (ty, v, w) => (ty, v, fun x => .member c k (w x))
  | .base c k e => (oldRootTemp e).map fun (ty, v, w) => (ty, v, fun x => .base c k (w x))
  | .deref (.index et false (.decay aty e) i) =>
    (oldRootTemp e).map fun (ty, v, w) => (ty, v, fun x => .deref (.index et false (.decay aty (w x)) i))
  | _ => none

/-- The `rootTempConst` of S42. -/
def oldRootTempConst : TExpr → Bool
  | .constObj (.temp ..) => true
  | .member _ _ e | .base _ _ e | .deref (.index _ false (.decay _ e) _) => oldRootTempConst e
  | _ => false

theorem extendRoots_old (g : Bool) (env : Env) (e : TExpr) (ty : Ty) (v : TExpr) (w : TExpr → TExpr)
    (h : oldRootTemp e = some (ty, v, w)) (hm : env.extendsInTree = false) :
    extendRoots g env .keep e = .found env.newTemp.1 (w (.extend env.newTemp.2 g ty v))
      [(env.newTemp.2, ty, v, oldRootTempConst e)] := by
  fun_induction oldRootTemp e generalizing w with
  | case1 t x => simp at h; obtain ⟨rfl, rfl, rfl⟩ := h; simp [extendRoots, oldRootTempConst, ExtendSub.keep]
  | case2 t x => simp at h; obtain ⟨rfl, rfl, rfl⟩ := h; simp [extendRoots, oldRootTempConst, ExtendSub.keep, hm]
  | case3 c k x ih =>
    simp only [Option.map_eq_some_iff] at h
    obtain ⟨⟨t, v', w'⟩, h1, h2⟩ := h
    simp at h2; obtain ⟨rfl, rfl, rfl⟩ := h2
    simp [extendRoots, ih w' h1, Extended.map, oldRootTempConst]
  | case4 c k x ih =>
    simp only [Option.map_eq_some_iff] at h
    obtain ⟨⟨t, v', w'⟩, h1, h2⟩ := h
    simp at h2; obtain ⟨rfl, rfl, rfl⟩ := h2
    simp [extendRoots, ih w' h1, Extended.map, oldRootTempConst]
  | case5 et aty x i ih =>
    simp only [Option.map_eq_some_iff] at h
    obtain ⟨⟨t, v', w'⟩, h1, h2⟩ := h
    simp at h2; obtain ⟨rfl, rfl, rfl⟩ := h2
    simp [extendRoots, ih w' h1, Extended.map, oldRootTempConst]
  | case6 => simp at h

theorem extendRoots_comma (g : Bool) (env : Env) (a b : TExpr) :
    extendRoots g env .keep (.comma a b) = (extendRoots g env .keep b).map (.comma a) := by
  simp [extendRoots]

theorem extendRoots_cond_left (g : Bool) (env : Env) (c a b : TExpr) (ha : extendRoots g env .keep a = .none) :
    extendRoots g env .keep (.cond true c a b) = (extendRoots g env .keep b).map (.cond true c a) := by
  simp [extendRoots, ha]

theorem boundTemp_var (o : Obj) (g : Bool) : boundTemp (.var o g) = false := by
  simp [boundTemp, extendRoots]

theorem boundTemp_old (e : TExpr) (ty : Ty) (v : TExpr) (w : TExpr → TExpr) (h : oldRootTemp e = some (ty, v, w)) :
    boundTemp e = true := by
  simp [boundTemp, extendRoots_old false {} e ty v w h rfl]

theorem condGlvalue_lvalue (cls : Bool) (ra rb : R) (ha : ra.cat = .lvalue) (hb : rb.cat = .lvalue) :
    condGlvalue cls ra rb = (ra.ty == rb.ty) := by
  simp only [condGlvalue, ha, hb]
  cases cls <;> cases (ra.ty == rb.ty) <;> rfl

theorem condGlvalue_class_xvalue (ra rb : R) (ha : ra.cat = .xvalue) : condGlvalue true ra rb = false := by
  simp only [condGlvalue, ha]
  cases rb.cat <;> cases (ra.ty == rb.ty) <;> rfl

theorem condGlvalue_prvalue (cls : Bool) (ra rb : R) (ha : ra.cat = .prvalue) : condGlvalue cls ra rb = false := by
  simp only [condGlvalue, ha]
  cases rb.cat <;> cases cls <;> cases (ra.ty == rb.ty) <;> rfl

theorem refPrvalue_not_class (c : Bool) (r : R) (h : ∀ k, r.ty ≠ .classT k) : refPrvalue c r = r := by
  unfold refPrvalue
  split
  · rename_i k hk; exact absurd hk (h k)
  · rfl

theorem refPrvalue_glvalue (c : Bool) (r : R) (h : r.cat ≠ .prvalue) : refPrvalue c r = r := by
  have hp : (r.cat == Cat.prvalue) = false := by
    cases hc : r.cat
    · rfl
    · rfl
    · exact absurd hc h
  unfold refPrvalue
  split <;> simp [hp]

theorem refPrvalue_not_const (r : R) : refPrvalue false r = r := by
  unfold refPrvalue
  split <;> simp

/-- The uses `.variable` and `.cast` are none of those with rules of their own. -/
theorem refUse_plain : (RefUse.variable == RefUse.returned) = false ∧ (RefUse.variable == RefUse.member) = false ∧
    (RefUse.variable == RefUse.memInit) = false ∧ (RefUse.cast == RefUse.returned) = false ∧
    (RefUse.cast == RefUse.member) = false ∧ (RefUse.cast == RefUse.memInit) = false :=
  ⟨rfl, rfl, rfl, rfl, rfl, rfl⟩

theorem bindRefOf_cast_direct (conv : Ty → R → Except Err TExpr) (env : Env) (c : Bool) (t : Ty) (r : R)
    (p : TExpr) (h : bindRefOf conv env c t false r .variable = .ok (p, none)) :
    bindRefOf conv env c t false r .cast = .ok (p, none) := by
  obtain ⟨e1, e2, e3, e4, e5, e6⟩ := refUse_plain
  unfold bindRefOf at *
  simp only [e1, e2, e3, e4, e5, e6, Bool.or_false, Bool.false_and, Bool.false_eq_true, ite_false] at h ⊢
  split
  · rename_i c1; simp only [c1, ↓reduceIte] at h; exact h
  · rename_i c1; simp only [c1, ↓reduceIte, Bool.false_eq_true] at h
    split
    · rename_i c2; simp only [c2, ↓reduceIte] at h; exact h
    · rename_i c2; simp only [c2, ↓reduceIte, Bool.false_eq_true] at h
      split
      · rename_i c3; simp only [c3, ↓reduceIte] at h; exact h
      · rename_i c3; simp only [c3, ↓reduceIte, Bool.false_eq_true] at h
        simp only [bind, Except.bind] at h ⊢
        split at h
        · simp at h
        · cases hd : env.dtorCheck t <;> simp [hd, pure, Except.pure] at h

theorem bindRefWith_cast_direct (conv : Ty → R → Except Err TExpr) (env : Env) (c : Bool) (t : Ty) (r : R)
    (p : TExpr) (h : bindRefWith conv env c t false r .variable = .ok (p, none)) :
    bindRefWith conv env c t false r .cast = .ok (p, none) := by
  unfold bindRefWith at *
  -- S92: the overload set resolved and the reference to function bound before `refOperand`, neither by the use
  cases hR : env.resolveOvl (.ref c t false) r with
  | error e => simp [hR, bind, Except.bind] at h
  | ok r0 =>
    simp only [hR, bind, Except.bind] at h ⊢
    cases t
    case func => exact h
    all_goals
      (revert h
       generalize hT : refOperand env c _ false r0 = x
       intro h
       cases x with
       | error e => simp [bind, Except.bind] at h
       | ok r1 =>
         simp only [bind, Except.bind] at h ⊢
         exact bindRefOf_cast_direct conv env c _ r1 p h)

theorem bindRefOf_cast_temp (conv : Ty → R → Except Err TExpr) (env : Env) (c : Bool) (t : Ty) (r : R)
    (p v : TExpr) (h : bindRefOf conv env c t false r .variable = .ok (p, some v)) :
    bindRefOf conv env c t false r .cast = .ok (.addr (.constObj (.temp t v)), none) := by
  obtain ⟨e1, e2, e3, e4, e5, e6⟩ := refUse_plain
  unfold bindRefOf at *
  simp only [e1, e2, e3, e4, e5, e6, Bool.or_false, Bool.false_and, Bool.false_eq_true, ite_false] at h ⊢
  split
  · rename_i c1; simp only [c1, ↓reduceIte] at h; simp [pure, Except.pure] at h
  · rename_i c1; simp only [c1, ↓reduceIte, Bool.false_eq_true] at h
    split
    · rename_i c2; simp only [c2, ↓reduceIte] at h; simp [err] at h
    · rename_i c2; simp only [c2, ↓reduceIte, Bool.false_eq_true] at h
      split
      · rename_i c3; simp only [c3, ↓reduceIte] at h; simp [pure, Except.pure] at h
      · rename_i c3; simp only [c3, ↓reduceIte, Bool.false_eq_true] at h
        simp only [bind, Except.bind] at h ⊢
        split at h
        · simp at h
        · cases hd : env.dtorCheck t <;> simp_all [pure, Except.pure]

theorem bindRefWith_cast_temp (conv : Ty → R → Except Err TExpr) (env : Env) (c : Bool) (t : Ty) (r : R)
    (p v : TExpr) (h : bindRefWith conv env c t false r .variable = .ok (p, some v)) :
    bindRefWith conv env c t false r .cast = .ok (.addr (.constObj (.temp t v)), none) := by
  unfold bindRefWith at *
  -- S92: the overload set resolved and the reference to function bound before `refOperand`, neither by the use
  cases hR : env.resolveOvl (.ref c t false) r with
  | error e => simp [hR, bind, Except.bind] at h
  | ok r0 =>
    simp only [hR, bind, Except.bind] at h ⊢
    cases t
    case func =>
      exfalso
      revert h
      simp only [err, pure, Except.pure]
      split <;> simp
    all_goals
      (revert h
       generalize hT : refOperand env c _ false r0 = x
       intro h
       cases x with
       | error e => simp [bind, Except.bind] at h
       | ok r1 =>
         simp only [bind, Except.bind] at h ⊢
         exact bindRefOf_cast_temp conv env c _ r1 p v h)

theorem constEval_load_temp (t : Target) (L : Layouts) (consts : Consts) (ty : Ty) (b : Basic) (v : TExpr) :
    constEval t L consts (.load ty (.temp (.basic b) v)) = constEval t L consts v := by
  simp [constEval]

end Elab
end Cxx
