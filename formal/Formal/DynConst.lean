import Cxx.Eval.Machine
/-! `dynamic_cast` and polymorphic `typeid` in constant evaluation, and `type_info::operator==` (S50; MODEL.md 9.2).

- `dynCastPtr_null`, `constPtr_dynCast_null`: a `dynamic_cast` of the null pointer value to a pointer type is the null
  pointer value ([expr.dynamic.cast]/6), whatever the operand's dynamic type; `dynCastRefPtr_null`: the null pointer
  value as a glvalue's address is undefined; `typeidPtr_null_star`, `typeidPtr_null`: `typeid(*p)` of the null pointer
  value throws ([expr.typeid]/3), and otherwise it is undefined.
- `dynObj_unknown`, `dynCastPtr_unknown`, `typeidPtr_unknown`: a pointer to an object whose dynamic type constant
  evaluation does not know (`Consts.dynKnown`) is not constant, with the [I]'s reason (`dynUnknownVia`).
- `latticeRoot_nil`, `dynCastPtr_void_self`, `typeidPtr_self`: for a complete object whose dynamic type is known,
  `dynamic_cast` to cv void gives the pointer to it ([expr.dynamic.cast]/8) and `typeid` the `type_info` object of its
  class ([expr.typeid]/4).
- `dynClassOf_cls`, `dynTable_added`: the table the class's closing brace adds to `Consts.dyn` is `Env.dynClassOf`'s, the
  function `Elab.finish` writes `Program.dynClasses` with, and `Consts.dynTable` finds it by its class.
- `latticeRoot_moved`: the move of `latticeRoot` and `baseStep` into `Types.lean` kept their definitions (`S49.*`, copied
  from `8efb5c2`'s `Machine.lean`), so the machine is unchanged.
- `typeInfoSame_refl`, `typeInfoSame_symm`, `typeInfoSame_types`: `type_info::operator==`'s constant evaluation is
  reflexive and symmetric on `type_info` objects, and compares their types ([type.info]).
- `constEval_opCall_other`: an operator call of another function is not constant, as before S50.
- `callsImpl_none`: before the implementation's `std::type_info` is complete, `Env.callsImpl` is S49's.
- `constInitCx_ptr`: for automatic storage duration, a constexpr variable's pointer value that constant evaluation finds
  and that does not point into a temporary created within the evaluation is constant-initializable (the bug of S41 and
  S46 fixed). -/
namespace Cxx
open Cxx.Elab

namespace S49
/-- `baseStep` of `8efb5c2`'s `Machine.lean`. -/
def baseStep (L : Layouts) (root : Ty) (pre : List Nat) (k : Nat) : Bool :=
  match L.typeAt root pre with
  | .classT id => match L.cls? id with
    | some c => k < c.bases || k ≥ c.members.length
    | none => false
  | _ => false

/-- `latticeRoot` of `8efb5c2`'s `Machine.lean`. -/
def latticeRoot (L : Layouts) (root : Ty) (p : List Nat) : List Nat :=
  let rec up : Nat → List Nat → List Nat
    | 0, p => p
    | f + 1, p => match p.reverse with
      | k :: rpre => if baseStep L root rpre.reverse k then up f rpre.reverse else p
      | [] => p
  up p.length p
end S49

theorem baseStep_moved (L : Layouts) (root : Ty) (pre : List Nat) (k : Nat) :
    Eval.baseStep L root pre k = S49.baseStep L root pre k := rfl

theorem up_moved (L : Layouts) (root : Ty) : ∀ (f : Nat) (p : List Nat),
    Layouts.latticeRoot.up L root f p = S49.latticeRoot.up L root f p
  | 0, p => by simp [Layouts.latticeRoot.up, S49.latticeRoot.up]
  | f + 1, p => by
    unfold Layouts.latticeRoot.up S49.latticeRoot.up
    cases p.reverse with
    | nil => rfl
    | cons k rpre =>
      show (if L.baseStepAt root rpre.reverse k then _ else p) = (if S49.baseStep L root rpre.reverse k then _ else p)
      rw [up_moved L root f]
      rfl

theorem latticeRoot_moved (L : Layouts) (root : Ty) (p : List Nat) :
    Eval.latticeRoot L root p = S49.latticeRoot L root p := by
  simp only [Eval.latticeRoot, Layouts.latticeRoot, S49.latticeRoot]
  exact up_moved L root p.length p

theorem latticeRoot_nil (L : Layouts) (root : Ty) : L.latticeRoot root [] = [] := by
  simp [Layouts.latticeRoot, Layouts.latticeRoot.up]

theorem dynCastPtr_null (consts : Consts) (L : Layouts) (cls : Lookup.ClassId) (tgt : Option Lookup.ClassId) :
    consts.dynCastPtr L cls tgt .null = .ok .null := rfl

theorem constPtr_dynCast_null (t : Target) (L : Layouts) (consts : Consts) (cls : Lookup.ClassId)
    (tgt : Option Lookup.ClassId) (p : TExpr) (h : constPtr t L consts p = some .null) :
    constPtr t L consts (.dynCast cls tgt p) = some .null := by
  simp [constPtr, h, Consts.dynCastPtr, Except.toOption]

theorem dynCastRefPtr_null (consts : Consts) (L : Layouts) (cls c : Lookup.ClassId) :
    consts.dynCastRefPtr L cls c .null = .error .undefined := rfl

theorem typeidPtr_null_star (consts : Consts) (L : Layouts) (cls : Lookup.ClassId) :
    consts.typeidPtr L cls true .null = .error .badTypeid := rfl

theorem typeidPtr_null (consts : Consts) (L : Layouts) (cls : Lookup.ClassId) :
    consts.typeidPtr L cls false .null = .error .undefined := rfl

theorem dynObj_unknown (consts : Consts) (L : Layouts) (cls : Lookup.ClassId) (p : CPtr) (loc : CLoc)
    (hp : p.target = some loc) (hk : consts.dynKnown loc.root = false) :
    consts.dynObj L cls p = .error .dynUnknownVia := by
  simp [Consts.dynObj, hp, hk]

theorem dynCastPtr_unknown (consts : Consts) (L : Layouts) (cls : Lookup.ClassId) (tgt : Option Lookup.ClassId)
    (loc : CLoc) (i n : Nat) (s : Bool) (hp : (CPtr.elem loc i n s).target = some loc')
    (hk : consts.dynKnown loc'.root = false) :
    consts.dynCastPtr L cls tgt (.elem loc i n s) = .error .dynUnknownVia := by
  simp only [Consts.dynCastPtr, dynObj_unknown consts L cls _ loc' hp hk]
  rfl

theorem typeidPtr_unknown (consts : Consts) (L : Layouts) (cls : Lookup.ClassId) (star : Bool)
    (loc : CLoc) (i n : Nat) (s : Bool) (hp : (CPtr.elem loc i n s).target = some loc')
    (hk : consts.dynKnown loc'.root = false) :
    consts.typeidPtr L cls star (.elem loc i n s) = .error .dynUnknownVia := by
  simp only [Consts.typeidPtr, dynObj_unknown consts L cls _ loc' hp hk]
  rfl

/-- [expr.dynamic.cast]/8: `dynamic_cast` to cv void of a pointer to a complete object of the polymorphic class `cls`,
whose dynamic type constant evaluation knows, is the pointer to it. -/
theorem dynCastPtr_void_self (consts : Consts) (L : Layouts) (cls : Lookup.ClassId) (r : CRoot) (rt : Ty)
    (hk : consts.dynKnown r = true) (hr : consts.rootTy r = some rt) (ht : L.typeAt rt [] = .classT cls) :
    consts.dynCastPtr L cls none (.elem { root := r } 0 1 true) = .ok (.elem { root := r } 0 1 true) := by
  simp [Consts.dynCastPtr, Consts.dynObj, CPtr.target, hk, hr, ht, latticeRoot_nil, Consts.ptrTo]
  rfl

/-- [expr.typeid]/4: `typeid` of such an object is the `type_info` object of its class. -/
theorem typeidPtr_self (consts : Consts) (L : Layouts) (cls : Lookup.ClassId) (star : Bool) (r : CRoot) (rt : Ty)
    (hk : consts.dynKnown r = true) (hr : consts.rootTy r = some rt) (ht : L.typeAt rt [] = .classT cls) :
    consts.typeidPtr L cls star (.elem { root := r } 0 1 true) =
      .ok (.elem { root := .typeInfo (.classT cls) } 0 1 true) := by
  simp [Consts.typeidPtr, Consts.dynObj, CPtr.target, hk, hr, ht, latticeRoot_nil]
  rfl

theorem dynClassOf_cls (env : Env) (ci : ClassInfo) : (env.dynClassOf ci).cls = ci.id := rfl

/-- The table a class's closing brace adds (`Env.dynClassOf`) is the one `Consts.dynTable` finds for the class. -/
theorem dynTable_added (consts : Consts) (env : Env) (ci : ClassInfo) :
    ({ consts with dyn := env.dynClassOf ci :: consts.dyn } : Consts).dynTable ci.id = some (env.dynClassOf ci) := by
  simp [Consts.dynTable, List.find?, dynClassOf_cls]

theorem typeInfoSame_refl (ty : Ty) :
    typeInfoSame { root := .typeInfo ty } { root := .typeInfo ty } = some true := by
  simp [typeInfoSame]

theorem typeInfoSame_symm (x y : CLoc) : typeInfoSame x y = typeInfoSame y x := by
  rcases x with ⟨xr, xp⟩
  rcases y with ⟨yr, yp⟩
  cases xr <;> cases yr <;> cases xp <;> cases yp <;> simp only [typeInfoSame]
  rename_i u v
  show some (Ty.beq u v) = some (Ty.beq v u)
  by_cases h : u = v
  · subst h; rfl
  · have h1 : Ty.beq u v = false := by
      cases hb : Ty.beq u v
      · rfl
      · exact absurd ((Ty.beq_iff u v).mp hb) h
    have h2 : Ty.beq v u = false := by
      cases hb : Ty.beq v u
      · rfl
      · exact absurd ((Ty.beq_iff v u).mp hb).symm h
    rw [h1, h2]

theorem typeInfoSame_types (u v : Ty) :
    typeInfoSame { root := .typeInfo u } { root := .typeInfo v } = some (u == v) := rfl

theorem constEval_opCall_other (t : Target) (L : Layouts) (consts : Consts) (rev : Bool) (c : Lookup.ClassId)
    (f : Lookup.FunId) (o a : TExpr) (v : Bool) (s s' : Seq) (vc : Option VCall) (h : consts.typeInfoEq ≠ some f) :
    constEval t L consts (.opCall rev (.mcall c f o [a] v s vc) s') = none := by
  simp [constEval, h]

theorem callsImpl_none (env : Env) (e : TExpr) (h : env.consts.typeInfoEq = none) :
    env.callsImpl e = (e.callees 100000).any env.implFun := by
  simp only [Env.callsImpl, h]
  congr 1
  funext f
  simp

theorem constInitCx_ptr (t : Target) (L : Layouts) (consts : Consts) (fuel : Nat) (e : TExpr) (p : CPtr)
    (hp : constPtr t L consts e = some p) (hn : ∀ a i n s, p = .elem a i n s → a.root.isTemp = false) :
    constInitCx t L consts true (fuel + 1) e = true := by
  cases p with
  | null => simp [constInitCx, hp]
  | fn _ => simp [constInitCx, hp]
  | elem a i n s => simp [constInitCx, hp, hn a i n s rfl]

end Cxx
