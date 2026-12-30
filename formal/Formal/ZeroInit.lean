import Cxx.Eval.Const
/-! S65: no zero-initialization of a subobject a user-provided constructor initializes ([dcl.init.aggr]/6.2, [dcl.init.list]/3.5,
[dcl.init.general]/9.1; `TExpr.uninit`, `Env.markUninit`, `uninitPaths`, `Env.zeroOutside`, `Env.zeroSplit`, `Env.buildInits`,
`buildZeroes`). The cheap properties:

- `markUninit_user`, `markUninit_not_user`: an element's or member's initialization that is one step by a user-provided
  constructor is marked, and no other is changed; `wholeInit_marked`: the marked step is still an initialization of the object as
  a whole, so a declaration or new-expression initialized by it is not zeroed first (as before S65).
- `zeroSplit_unmarked`, `zeroSplit_not_zero`, `buildInits_unmarked`, `buildZeroes_unmarked`: an initialization without marks,
  in particular every one whose classes have no user-provided constructor, is unchanged: zeroed as a whole first, as before S65.
- `zeroSplit_marked`, `buildZeroes_marked`: with a mark, the object is not zeroed as a whole; `zeroOutside_excluded`: the
  marked subobject gets no zero step, and `zeroOutside_outside`: a subobject containing no marked one is zeroed as a whole. -/
namespace Cxx.Elab

theorem markUninit_user (env : Env) (ty : Ty) (p : List Nat) (e : TExpr) (h : env.userInit e = true) :
    env.markUninit ty p [(p, e)] = [(p, .uninit ty), (p, e)] := by
  simp [Env.markUninit, h]

theorem markUninit_not_user (env : Env) (ty : Ty) (p : List Nat) (e : TExpr) (h : env.userInit e = false) :
    env.markUninit ty p [(p, e)] = [(p, e)] := by
  simp [Env.markUninit, h]

theorem wholeInit_marked (p : List Nat) (ty : Ty) (e : TExpr) :
    wholeInit p [(p, .uninit ty), (p, e)] = some e := by
  simp [wholeInit]

theorem zeroSplit_not_zero (env : Env) (ty : Ty) (inits : List (List Nat × TExpr)) :
    env.zeroSplit ty (false, inits) = (false, inits) := by
  simp [Env.zeroSplit]

theorem zeroSplit_unmarked (env : Env) (ty : Ty) (z : Bool) (inits : List (List Nat × TExpr))
    (h : uninitPaths 1000 inits = []) : env.zeroSplit ty (z, inits) = (z, inits) := by
  cases z <;> simp [Env.zeroSplit, h]

theorem zeroSplit_marked (env : Env) (ty : Ty) (inits : List (List Nat × TExpr)) (h : uninitPaths 1000 inits ≠ []) :
    (env.zeroSplit ty (true, inits)).1 = false := by
  unfold Env.zeroSplit
  split <;> simp_all

theorem buildInits_unmarked (env : Env) (ty : Ty) (inits : List (List Nat × TExpr)) (h : uninitPaths 1000 inits = []) :
    env.buildInits ty inits = inits := by
  simp [Env.buildInits, h]

theorem buildZeroes_unmarked (inits : List (List Nat × TExpr)) (h : uninitPaths 1000 inits = []) :
    buildZeroes inits = true := by
  simp [buildZeroes, h]

theorem buildZeroes_marked (inits : List (List Nat × TExpr)) (h : uninitPaths 1000 inits ≠ []) :
    buildZeroes inits = false := by
  simpa [buildZeroes] using h

theorem zeroOutside_excluded (env : Env) (fuel : Nat) (ty : Ty) (path : List Nat) (ex : List (List Nat)) (h : path ∈ ex) :
    env.zeroOutside (fuel + 1) ty path ex = [] := by
  have : ex.any (· == path) = true := List.any_eq_true.mpr ⟨path, h, by simp⟩
  simp [Env.zeroOutside, this]

theorem zeroOutside_outside (env : Env) (fuel : Nat) (ty : Ty) (path : List Nat) (ex : List (List Nat))
    (h : ∀ q ∈ ex, ¬ path.isPrefixOf q = true) : env.zeroOutside (fuel + 1) ty path ex = [(path, .zero ty)] := by
  have h1 : ex.any (· == path) = false := by
    rw [List.any_eq_false]
    intro q hq heq
    have := h q hq
    simp at heq
    subst heq
    exact this (List.isPrefixOf_iff_prefix.mpr (List.prefix_refl _))
  have h2 : ex.any (path.isPrefixOf ·) = false := by
    rw [List.any_eq_false]; exact h
  simp [Env.zeroOutside, h1, h2]

theorem uninitPaths_nil (fuel : Nat) : uninitPaths fuel [] = [] := by
  cases fuel <;> simp [uninitPaths]

end Cxx.Elab
