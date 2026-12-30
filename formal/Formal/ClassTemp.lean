import Cxx.Sema.Elab
/-! Class temporaries within constant expressions (S48; [expr.const.core]/2, [class.temporary]/1, /4, [intro.object]/9;
MODEL.md 9.2; `CRoot.temp`, `tempVals`, `tempValsL`, `constPath`, `constRead`, `cmpPtr`, `CPtr.diff`, `constInit`,
`whyNot` in `Cxx/Sema/Elab.lean`).

- `constPath_temp`, `constPath_constObj_temp`: a class temporary whose prvalue's values constant evaluation finds, and
  whose destruction invokes no non-constexpr function (S51: nor a user-provided constexpr destructor, `Consts.cxDtors`), is the root `CRoot.temp` with those values, its bit-fields' reduced
  (`bitVals`, S49), last write first;
  `constPath_temp_userDtor`: one whose destruction does has none.
- `tempValsL_lit`, `tempVals_build_lit`: an aggregate initialization by literals gives its values at their paths.
- `constRead_temp`: a read in such a root is `constCell` over its values, so `constRead_temp_member` gives a member's
  initializer's value.
- `cmpPtr_temp_ne_eq`, `diff_temp`: a pointer into a temporary created within the evaluation never compares equal to
  another non-null pointer, and its difference with another pointer is not constant: two temporaries are two objects.
- `staticPtr_temp`, `constInit_addr_temp`: `constInit` accepts no pointer into such a root.
- `whyNot_temp_userDtor`: a temporary whose destruction invokes a non-constexpr function is `NotConstant.call`.
- `constInit_mono` (`Formal/ConstMono.lean`) is stated for today's evaluators, so S48 keeps every initializer S45 accepted. -/
namespace Cxx
namespace Elab

theorem constPath_temp (t : Target) (L : Layouts) (consts : Consts) (c : Lookup.ClassId) (v : TExpr)
    (vals : List (List Nat × CVal)) (sc : List (List Nat × CScalar))
    (hd : c ∉ consts.userDtors) (hx : consts.cxDtors.lookup c = none) (hv : tempVals t L consts v = some vals)
    (hs : (bitVals t L (.classT c) vals).mapM (fun (p, x) => x.scalar?.map (p, ·)) = some sc) :
    constPath t L consts (.temp (.classT c) v) = some { root := .temp (.classT c) sc.reverse } := by
  simp [constPath, hd, hx, hv, hs]

theorem constPath_constObj_temp (t : Target) (L : Layouts) (consts : Consts) (c : Lookup.ClassId) (v : TExpr)
    (vals : List (List Nat × CVal)) (sc : List (List Nat × CScalar))
    (hd : c ∉ consts.userDtors) (hx : consts.cxDtors.lookup c = none) (hv : tempVals t L consts v = some vals)
    (hs : (bitVals t L (.classT c) vals).mapM (fun (p, x) => x.scalar?.map (p, ·)) = some sc) :
    constPath t L consts (.constObj (.temp (.classT c) v)) = some { root := .temp (.classT c) sc.reverse } := by
  simp [constPath, hd, hx, hv, hs]

theorem constPath_temp_userDtor (t : Target) (L : Layouts) (consts : Consts) (c : Lookup.ClassId) (v : TExpr)
    (hd : c ∈ consts.userDtors) :
    constPath t L consts (.temp (.classT c) v) = none := by
  simp [constPath, hd]

/-- (S57: after the records of the unions the literal's path goes through, `unionMarks`.) -/
theorem tempValsL_lit (t : Target) (L : Layouts) (consts : Consts) (ty : Ty) (p : List Nat) (b : Basic) (n : Int)
    (rest : List (List Nat × TExpr)) (more : List (List Nat × CVal))
    (h : tempValsL t L consts ty rest = some more) :
    tempValsL t L consts ty ((p, .intLit b n) :: rest) = some (unionMarks L ty p ++ (p, .int n) :: more) := by
  simp [tempValsL, tempVals, h, scalarWrite, constEval]

/-- (S57: after the records of a union's zero-initialization and of the unions the path goes through.) -/
theorem tempVals_build_lit (t : Target) (L : Layouts) (consts : Consts) (ty : Ty) (k : Nat) (b : Basic) (n : Int) :
    tempVals t L consts (.build ty [([k], .intLit b n)]) =
      some (zeroMark L ty [] ++ unionMarks L ty [k] ++ [([k], .int n)]) := by
  simp [tempVals, tempValsL, scalarWrite, constEval, buildZeroes, uninitPaths]

theorem constRead_temp (t : Target) (L : Layouts) (consts : Consts) (ty : Ty) (vals : List (List Nat × CScalar))
    (path : List Nat) :
    constRead t L consts { root := .temp ty vals, path := path } =
      constCell L ty (vals.map fun (p, v) => (p, v.val)) path [] := rfl

/-- The member `k` of a temporary of a class that is not a union, whose member `k` is not a bit-field, of type `int`,
written by the value `n` at `[k]`: its read is `n`. -/
theorem constRead_temp_member (t : Target) (L : Layouts) (consts : Consts) (c : Lookup.ClassId) (cl : ClassLayout) (k : Nat)
    (n : Int) (hc : L.cls? c = some cl) (hu : cl.isUnion = false) (hm : cl.members[k]? = some (.basic .int))
    (hw : cl.widths[k]? = none) :
    constRead t L consts { root := .temp (.classT c) [([k], .int n)], path := [k] } = some (.int n) := by
  simp [constRead, constCell, hc, hu, hm, hw, CScalar.val]

theorem cmpPtr_temp_ne_eq (t : Target) (L : Layouts) (consts : Consts) (a b : CLoc) (i j n m : Nat) (s s' : Bool)
    (ha : a.root.isTemp = true) :
    cmpPtr t L consts (.elem a i n s) (.elem b j m s') ≠ .eq := by
  obtain ⟨ty, vals, hr⟩ : ∃ ty vals, a.root = .temp ty vals := by
    cases h : a.root <;> simp_all [CRoot.isTemp]
  unfold cmpPtr
  simp only [hr]
  (repeat' split) <;> simp_all [CRoot.isTemp]

theorem diff_temp (a b : CLoc) (i j n m : Nat) (s s' : Bool) (ha : a.root.isTemp = true) :
    (CPtr.elem a i n s).diff (.elem b j m s') = none := by
  simp [CPtr.diff, ha]

theorem staticPtr_temp (ty : Ty) (vals : List (List Nat × CScalar)) :
    (CRoot.temp ty vals).static = false := rfl

theorem constInit_addr_temp (t : Target) (L : Layouts) (consts : Consts) (fuel : Nat) (x : TExpr) (a : CLoc)
    (i n : Nat) (s : Bool) (ha : a.root.isTemp = true)
    (hp : constPtr t L consts (.addr x) = some (.elem a i n s)) :
    constInit t L consts (fuel + 1) (.addr x) = false := by
  have hs : a.root.static = false := by
    cases hr : a.root <;> simp_all [CRoot.isTemp, CRoot.static]
  rw [constInit]
  simp [hp, hs]

theorem whyNot_temp_userDtor (t : Target) (L : Layouts) (consts : Consts) (notUsable : Lookup.VarId → Bool)
    (userFn : Lookup.FunId → Bool → NotConstant) (fuel : Nat) (c : Lookup.ClassId) (v : TExpr)
    (hw : whyNot t L consts notUsable userFn fuel v = .unknown) (hd : c ∈ consts.userDtors) :
    whyNot t L consts notUsable userFn (fuel + 1) (.temp (.classT c) v) = .call := by
  rw [whyNot]
  simp [hw, hd]

end Elab
end Cxx
