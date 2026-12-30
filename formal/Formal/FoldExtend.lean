import Cxx.Eval.Const
/-! References to temporaries extended by calls of constexpr functions (S54; [class.temporary]/6, [expr.const.init]/1, /2,
[basic.start.static]/2; MODEL.md 9.2): `Env.foldExtends` folds the initializer of each temporary a reference extends
that the constant evaluation reaches, and `Env.foldStep` folds those first.

- `foldExtends_extend`: a folded `extend` keeps its temporary's ID, storage duration and type; only its initializer
  changes.
- `foldExtends_var`, `foldExtends_lit`, `foldExtends_call`: an expression the walk does not enter is left as it is, so
  an initialization with no temporary a reference extends folds as S53's did (`foldStep_old` in `Formal/ConstMode.lean`
  restated with that premise).
- `foldExtends_zero`: no fuel, no change.
- `resultAt_extend_dead`: a result pointing into a temporary a reference in an invoked function's body extends, whose
  storage ended with that reference's block, is `localResult`, never a constant value (S63: restated for an allocation that
  is not one a non-placement new-expression made, whose result is `dynamicResult`). -/
namespace Cxx

namespace Elab

theorem foldExtends_zero (env : Env) (e : TExpr) : env.foldExtends 0 e = .ok e := by
  simp [Env.foldExtends]

theorem foldExtends_extend (env : Env) (fuel : Nat) (tmp : Lookup.TempId) (g : Bool) (ty : Ty) (v x : TExpr)
    (h : env.foldExtends (fuel + 1) (.extend tmp g ty v) = .ok x) : ∃ v', x = .extend tmp g ty v' := by
  cases v <;> simp only [Env.foldExtends, bind, Except.bind] at h <;> split at h <;> (try split at h) <;>
    (try cases h) <;> exact ⟨_, rfl⟩

theorem foldExtends_var (env : Env) (fuel : Nat) (o : Obj) (g : Bool) :
    env.foldExtends fuel (.var o g) = .ok (.var o g) := by
  cases fuel <;> simp [Env.foldExtends]

theorem foldExtends_lit (env : Env) (fuel : Nat) (b : Basic) (v : Int) :
    env.foldExtends fuel (.intLit b v) = .ok (.intLit b v) := by
  cases fuel <;> simp [Env.foldExtends]

theorem foldExtends_call (env : Env) (fuel : Nat) (f : Lookup.FunId) (args : List TExpr) (s : Seq) :
    env.foldExtends fuel (.call f args s) = .ok (.call f args s) := by
  cases fuel <;> simp [Env.foldExtends]

end Elab

namespace Eval
open Elab (NotConstant)

theorem resultAt_extend_dead (s : State) (a : Nat) (path : List Nat) (i n : Nat) (single : Bool)
    (h0 : s.outside.find? (·.alloc == a) = none) (h1 : s.cstrs.find? (·.alloc == a) = none)
    (hi : s.ctinfos.find? (·.2 == a) = none) (hu : s.cunspec.any (·.2 == a) = false)
    (ht : a ∉ s.ctemps) (he : a ∈ s.cextends)
    (hd : ((s.allocs[a]?).map (·.live)).getD false = false)
    (hn : ((s.allocs[a]?).map (·.dynamic)).getD false = false) :
    resultAt s a path i n single = .error .localResult := by
  simp [resultAt, h0, h1, hi, hu, ht, he, hd, hn]

end Eval

end Cxx
