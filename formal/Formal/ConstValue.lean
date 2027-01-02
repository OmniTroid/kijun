import Cxx.Sema.Elab
/-! Constant values of pointers, references and pointers to data members, and static_assert-declarations
([expr.const.core]/2, [expr.const.init], [expr.add]/4, [expr.eq]/4, [expr.rel]/5, [dcl.pre]/13; MODEL.md 9.2, S41;
`Elab.constEval`, `Elab.constPtr`, `Elab.constPath`, `Elab.cmpPtr`, `Elab.staticAssertVerdict` in
`Cxx/Sema/Elab.lean`).

- `staticAssertVerdict_ok`, `staticAssertVerdict_error`: the condition of a static_assert-declaration is decided by
  `constEval` where it finds a value (true or false, so the declaration has no effect or fails), and a rule of
  `NotConstant` (ill-formed, or `unknown`, not in the reference yet) is named only where it finds none; so a
  condition `constEval` finds nonzero is never ill-formed.
- `constPath_var`, `constPath_deref_addr_var`: a variable designates its own object, and `*&x` designates `x`'s;
  `constPath_deref_addr_member`: so does `*&x.m` the member, for a member of a variable whose type is known.
- `constPath_reference`: a reference usable in constant expressions, kept as the pointer to what it refers to,
  designates the object that pointer points to.
- `add_within`, `add_null`: pointer arithmetic that constant evaluation finds defined stays within the array object
  it started in, its element at most the hypothetical one past the end ([expr.add]/4); the null pointer value plus a
  value other than zero is undefined.
- `diff_add`: the difference of `p + j` and `p` is `j` ([expr.add]/5), for a pointer into an object other than (S54) a
  string literal object of an evaluation within the constant evaluation (`CRoot.isFreshStr`) or a
  temporary created within the evaluation (S48: two such temporaries are two objects, `CPtr.diff` none).
- `cmpPtr_null`, `ptrCmpResult_eq_ne`: null pointer values compare equal; `==` and `!=` give opposite results
  wherever either is specified. -/
namespace Cxx

namespace Elab

theorem staticAssertVerdict_ok (t : Target) (L : Layouts) (consts : Consts) (nu : Lookup.VarId → Bool)
    (uf : Lookup.FunId → Bool → NotConstant) (e : TExpr) (v : Int) (h : constEval t L consts e = some v) :
    staticAssertVerdict t L consts nu uf e = .ok (v != 0) := by
  simp [staticAssertVerdict, h]

theorem staticAssertVerdict_error (t : Target) (L : Layouts) (consts : Consts) (nu : Lookup.VarId → Bool)
    (uf : Lookup.FunId → Bool → NotConstant) (e : TExpr) (r : NotConstant)
    (h : staticAssertVerdict t L consts nu uf e = .error r) : constEval t L consts e = none := by
  unfold staticAssertVerdict at h
  cases hc : constEval t L consts e with
  | none => rfl
  | some v => simp [hc] at h

theorem constPath_var (t : Target) (L : Layouts) (consts : Consts) (o : Obj) (g : Bool) :
    constPath t L consts (.var o g) = some { root := .obj o g } := by
  simp [constPath]

theorem constPath_deref_addr_var (t : Target) (L : Layouts) (consts : Consts) (o : Obj) (g : Bool) :
    constPath t L consts (.deref (.addr (.var o g))) = some { root := .obj o g } := by
  simp [constPath, constPtr, Consts.ptrTo, CPtr.target]

theorem constPath_deref_addr_member (t : Target) (L : Layouts) (consts : Consts) (o : Obj) (g : Bool)
    (c : Lookup.ClassId) (k : Nat) (rt : Ty) (h : consts.rootTy (.obj o g) = some rt)
    (hn : ∀ c' e n, L.typeAt rt [] ≠ .array c' e n) (hv : (L.cls? c).any (fun x => x.isVirtualSlot k) = false) :
    constPath t L consts (.deref (.addr (.member c k (.var o g)))) = some { root := .obj o g, path := [k] } := by
  cases hty : L.typeAt rt [] with
  | array c' e n => exact absurd hty (hn c' e n)
  | _ => simp [constPath, constPtr, Consts.ptrTo, h, hty, CPtr.target, hv]

theorem constPath_reference (t : Target) (L : Layouts) (consts : Consts) (id : Lookup.VarId) (g : Bool)
    (c : Bool) (ty : Ty) (p : CPtr) (rv : Bool) (h : consts.vals.lookup (.var id) = some (.ref c ty rv, [([], .ptr p)])) :
    constPath t L consts (.refGlv (.load (.ptr c ty) (.var (.var id) g))) = p.target := by
  simp [constPath, constPtr, constRead, h, constCell]

theorem add_within (a : CLoc) (i n : Nat) (s : Bool) (j : Int) (q : CPtr)
    (h : CPtr.add (.elem a i n s) j = some q) : ∃ k, q = .elem a k n s ∧ k ≤ n := by
  simp only [CPtr.add] at h
  split at h
  · rename_i hk
    injection h with h
    subst h
    refine ⟨_, rfl, ?_⟩
    simp only [Int.ofNat_eq_natCast] at *
    simp at hk
    omega
  · cases h

theorem add_null (j : Int) (hj : j ≠ 0) : CPtr.add .null j = none := by
  simp [CPtr.add, hj]

theorem diff_add (a : CLoc) (i n : Nat) (s : Bool) (j : Int) (q : CPtr) (ha : a.root.isTemp = false)
    (hf : a.root.isFreshStr = false)
    (h : CPtr.add (.elem a i n s) j = some q) : q.diff (.elem a i n s) = some j := by
  simp only [CPtr.add] at h
  split at h
  · rename_i hk
    injection h with h
    subst h
    simp only [Int.ofNat_eq_natCast] at *
    simp at hk
    simp [CPtr.diff, ha, hf]
    omega
  · cases h

theorem cmpPtr_null (t : Target) (L : Layouts) (consts : Consts) : cmpPtr t L consts .null .null = .eq := rfl

theorem ptrCmpResult_eq_ne (o : PtrOrd) (b : Bool) (h : ptrCmpResult .eq o = some b) :
    ptrCmpResult .ne o = some (!b) := by
  cases o <;> simp [ptrCmpResult] at h ⊢ <;> exact h ▸ rfl

end Elab

end Cxx
