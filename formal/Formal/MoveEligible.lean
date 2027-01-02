import Cxx.Eval.Const
/-! Move-eligible operands of return statements (S54; [expr.prim.id.unqual]/15, [dcl.init.ref]/5): `moveEligible` makes an
id-expression designating a variable with automatic storage duration an xvalue, and changes nothing else.

- `moveEligible_auto`: a local or a parameter named by an id-expression is an xvalue.
- `moveEligible_static`: a variable with static storage duration keeps its category (a block static, a namespace-scope
  variable, a static data member).
- `moveEligible_expr`: the expression of the tree is never changed, only the category. -/
namespace Cxx

namespace Elab

theorem moveEligible_auto (n : String) (ref : Ref) (r : R) (v : Lookup.VarId) (h : r.e = .var (.var v) false)
    (hc : r.cat = .lvalue) : (moveEligible (.ident n ref) r).cat = .xvalue := by
  have hl : (Cat.lvalue == Cat.lvalue) = true := rfl
  unfold moveEligible
  rw [h]
  simp [hc, hl]

theorem moveEligible_static (e : Expr) (r : R) (v : Lookup.VarId) (h : r.e = .var (.var v) true) : moveEligible e r = r := by
  unfold moveEligible
  rw [h]
  split <;> simp_all

theorem moveEligible_expr (e : Expr) (r : R) (rv : Bool) : (moveEligible e r rv).e = r.e := by
  unfold moveEligible
  split <;> (try split) <;> rfl

end Elab

end Cxx
