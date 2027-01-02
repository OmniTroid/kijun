import Cxx.Sema.Elab
import Cxx.Syntax.Parser
/-! Type aliases of const-qualified types and the const of class prvalues ([dcl.type.cv]/1,
[basic.type.qualifier]/3, [dcl.ref]/1, [expr.type]/2; MODEL.md 3 and 14, S39; `Parse.qualify`,
`Parse.constOver`, `Parse.topConst`, `Parse.aliasType`, `Parse.kindsConflict` in `Cxx/Syntax/Parser.lean`,
`Lookup.printKind` in `Cxx/Sema/EventTypes.lean`, `Elab.prvalueConst` and `Elab.callResult` in
`Cxx/Sema/Elab.lean`).

- `qualify_false`, `qualify_not_array`: the decl-specifier-seq's `(const, type)` over a type that is not an
  array or (S93) a function type is what it was before S39 (`(c, t)`), and over any type without const unchanged;
  `qualify_array`: `const` over an array type is in its elements, the top-level const false; `qualify_func` (S93): over a
  function type it is ignored ([dcl.fct]/12).
- `alias_as_spelled`: a type alias of what a declarator gives (`aliasType`; an array's const already in its
  elements), used with or without a `const` of its own, gives the `(const, type)` that spelling its type
  there gives, redundant cv-qualifications ignored ([dcl.type.cv]/1); `alias_ref`: for a reference type the
  alias's const is dropped ([dcl.ref]/1).
- `constOver_idem`, `elemConst_constOver`: `const` over an array type twice is once, and leaves its elements
  const.
- `printKind_unqualified`, `kindsConflict_unqualified`, `sameEntity_unqualified`: for a kind whose const is
  false (every kind of a log before S39) the printer prints what it printed and the conflicts and
  identities are those of S38, so every earlier log is unchanged.
- `prvalueConst_not_class`, `callResult_class`, `callResult_unqualified`: the const of a prvalue survives only
  for a class type ([expr.type]/2), and a call of a function without a const-qualified return type has the
  result it had. -/
namespace Cxx

namespace Parse

theorem qualify_false (t : Ty) : qualify false t = (false, t) := by
  cases t <;> rfl

theorem qualify_not_array (c : Bool) (t : Ty) (h : ∀ k e n, t ≠ .array k e n) (hf : ∀ r ps cl rc, t ≠ .func r ps cl rc) :
    qualify c t = (c, t) := by
  cases t with
  | array k e n => exact absurd rfl (h k e n)
  | func r ps cl rc => exact absurd rfl (hf r ps cl rc)
  | _ => rfl

/-- S93, [dcl.fct]/12: `const` over a function type (a typedef-name's) is ignored. -/
theorem qualify_func (c : Bool) (r : Ty) (ps : List Ty) (cl rc : Bool) : qualify c (.func r ps cl rc) = (false, .func r ps cl rc) := rfl

theorem qualify_array (c k : Bool) (e : Ty) (n : Nat) :
    qualify c (.array k e n) = (false, if c then .array true (constOver e) n else .array k e n) := by
  cases c <;> rfl

theorem constOver_idem : ∀ t : Ty, constOver (constOver t) = constOver t
  | .array _ e _ => by simp [constOver, constOver_idem e]
  | .basic _ | .ptr .. | .ref .. | .enumT _ | .classT _ | .memPtr .. | .func .. => rfl

theorem elemConst_constOver (k : Bool) (e : Ty) (n : Nat) : elemConst (constOver (.array k e n)) = true := rfl

/-- What a declarator gives a type alias: `(c, t)` with an array's const in its elements (`c` false for an
array type). Using the alias with a `const` of its own (`c'`) gives what spelling `c t` there gives. -/
theorem alias_as_spelled (c c' : Bool) (t : Ty) (harr : ∀ k e n, t = .array k e n → c = false)
    (href : ∀ k u rv, t ≠ .ref k u rv) : qualify (c' || (aliasType c t).1) t = qualify (c' || c) t := by
  cases t with
  | array k e n => rw [harr k e n rfl]; rfl
  | ref k u rv => exact absurd rfl (href k u rv)
  | _ => rfl

theorem alias_ref (c k : Bool) (u : Ty) (rv : Bool) : aliasType c (.ref k u rv) = (false, .ref k u rv) := rfl

theorem topConst_false (t : Ty) : topConst false t = false := by
  cases t <;> rfl

theorem kindsConflict_unqualified (t u : Ty) (a b : Bool) :
    kindsConflict (.type t a false) (.type u b false) = some (t != u) := by
  simp [kindsConflict]

end Parse

namespace Lookup

theorem printKind_unqualified (t : Ty) (td : Bool) :
    printKind (.type t td false) = (if td then "typedef(" else "type(") ++ printTy t ++ ")" := by
  simp [printKind]

theorem sameEntity_unqualified (t u : Ty) (a b : Bool) :
    Kind.sameEntity (.type t a false) (.type u b false) = (t == u) := by
  simp [Kind.sameEntity]

end Lookup

namespace Elab

theorem prvalueConst_not_class (c : Bool) (t : Ty) (h : ∀ k, t ≠ .classT k) : prvalueConst c t = false := by
  cases t with
  | classT k => exact absurd rfl (h k)
  | _ => rfl

theorem callResult_class (k : Lookup.ClassId) (rc : Bool) (call : TExpr) :
    callResult (.classT k) rc call = { e := call, ty := .classT k, cat := .prvalue, const := rc } := rfl

/-- A call of a function whose return type is not const-qualified has the result S38 gave it: an lvalue of
the referenced type for an lvalue reference (S90: an xvalue for an rvalue reference), otherwise a prvalue of the return
type without const. -/
theorem callResult_unqualified (ret : Ty) (call : TExpr) :
    callResult ret false call = match ret with
      -- S92: a reference to function gives a function lvalue, the pointer the reference holds
      | .ref _ t@(.func ..) _ => { e := call, ty := t, cat := .lvalue }
      | .ref c t rv => { e := .refGlv call, ty := t, cat := if rv then .xvalue else .lvalue, const := c }
      | t => { e := call, ty := t, cat := .prvalue } := by
  cases ret with
  | ref c t rv => cases t <;> rfl
  | _ => rfl

end Elab

end Cxx
