import Cxx.Eval.Const
/-! String literal objects across evaluations (S54; [lex.string]/9, [basic.compound]/4, [intro.object]/9,
[expr.const.core]/2's bullet on potentially non-unique objects; MODEL.md 9.2): `CRoot.str` records the evaluation of the
string-literal a value is associated with (`Env.identify`), the pure evaluators' `cmpPtr` and the machine's `nonUnique`
decide two evaluations by one function (`couldOverlap`), and the machine's constant mode makes one allocation per
identity (`constStr`).

- `cmpPtr_str_self`: a pointer into the string literal object of a recorded evaluation compares equal to itself (the
  draft's `b3`: `p == q` for `q = p`, which keeps `p`'s identity).
- `cmpPtr_str_fresh_overlap`, `cmpPtr_str_fresh_apart`: two of different evaluations (here two within the evaluation)
  are `nonUnique` exactly where `couldOverlap` holds, unequal otherwise (`b5`, `b6`).
- `nonUnique_overlap`, `nonUnique_apart`: the machine decides the same pair by the same `couldOverlap`, so both
  evaluators give one answer.
- `diff_fresh`: the difference of two pointers into string literal objects of evaluations within the evaluation is not
  constant (`"foo" - "foo"`).
- `identifyStep_fresh`, `identifyStep_other`: storing a value gives each pointer of an evaluation within the constant
  evaluation the next identity, and leaves every other value as it is.
- `constStr_reuse`: a string literal object of a recorded identity is the allocation the evaluation already has for it,
  the state unchanged (`p` and `q = p` one object). -/
namespace Cxx

namespace Elab

theorem basic_bne_self (b : Basic) : (b != b) = false := by cases b <;> rfl

theorem cmpPtr_str_self (t : Target) (L : Layouts) (consts : Consts) (b : Basic) (us : List Nat) (k : Nat) (i n : Nat) :
    cmpPtr t L consts (.elem { root := .str b us (some k), path := [] } i n false)
      (.elem { root := .str b us (some k), path := [] } i n false) = .eq := by
  simp [cmpPtr, CPtr.offset, Consts.rootTy, basic_bne_self, CRoot.isTemp]

theorem cmpPtr_str_fresh_overlap (t : Target) (L : Layouts) (consts : Consts) (b : Basic) (u1 u2 : List Nat) (i j n m : Nat)
    (h : couldOverlap u1 u2 i j = true) :
    cmpPtr t L consts (.elem { root := .str b u1 none, path := [] } i n false)
      (.elem { root := .str b u2 none, path := [] } j m false) = .nonUnique := by
  simp [cmpPtr, h, basic_bne_self]

theorem cmpPtr_str_fresh_apart (t : Target) (L : Layouts) (consts : Consts) (b : Basic) (u1 u2 : List Nat) (i j n m : Nat)
    (h : couldOverlap u1 u2 i j = false) :
    cmpPtr t L consts (.elem { root := .str b u1 none, path := [] } i n false)
      (.elem { root := .str b u2 none, path := [] } j m false) = .ne := by
  simp [cmpPtr, h, basic_bne_self]

theorem diff_fresh (b : Basic) (us : List Nat) (path : List Nat) (i j n : Nat) (s : Bool) :
    CPtr.diff (.elem { root := .str b us none, path := path } i n s) (.elem { root := .str b us none, path := path } j n s) = none := by
  simp [CPtr.diff, CRoot.isFreshStr]

theorem identifyStep_fresh (env : Env) (out : List (List Nat × CVal)) (p : List Nat) (b : Basic) (us lp : List Nat)
    (i n : Nat) (s : Bool) :
    Env.identifyStep (env, out) (p, .ptr (.elem { root := .str b us none, path := lp } i n s)) =
      ({ env with nextStr := env.nextStr + 1 }, out ++ [(p, .ptr (.elem { root := .str b us (some env.nextStr), path := lp } i n s))]) := by
  simp [Env.identifyStep]

theorem identifyStep_other (env : Env) (out : List (List Nat × CVal)) (p : List Nat) (v : CVal)
    (h : ∀ b us lp i n s, v ≠ .ptr (.elem { root := .str b us none, path := lp } i n s)) :
    Env.identifyStep (env, out) (p, v) = (env, out ++ [(p, v)]) := by
  unfold Env.identifyStep
  split <;> simp_all

end Elab

namespace Eval
open Elab (couldOverlap)

theorem nonUnique_overlap (x y : ConstStr) (i j : Nat) (s : State) (hb : x.basic = y.basic)
    (h : couldOverlap x.units y.units i j = true) (hx : x.outside = false) (hy : y.outside = false) :
    (nonUnique x y i j).run s = .error (.notConst .nonUnique) s := by
  simp [nonUnique, hb, h, hx, hy, notConst, stop, Elab.basic_bne_self]

theorem nonUnique_apart (x y : ConstStr) (i j : Nat) (s : State) (hb : x.basic = y.basic)
    (h : couldOverlap x.units y.units i j = false) :
    (nonUnique x y i j).run s = .ok () s := by
  simp [nonUnique, hb, h, Elab.basic_bne_self]

theorem constStr_reuse (t : Target) (b : Basic) (units : List Nat) (outside : Bool) (k : Nat) (x : ConstStr) (s : State)
    (h : s.cstrs.find? (fun x => x.ev == some k && x.basic == b && x.units == units) = some x) :
    (constStr t b units outside (some k)).run s = .ok x.alloc s := by
  simp [constStr, bind, get, getThe, MonadStateOf.get, pure]
  simp [EStateM.run, EStateM.bind, EStateM.get, EStateM.pure, h]

end Eval

end Cxx
