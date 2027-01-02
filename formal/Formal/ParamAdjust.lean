import Cxx.Eval.Const
import Cxx.Syntax.Parser
/-! Parameters of array and function type, type aliases of function types and function type-ids (S93; [dcl.fct]/5, /12,
/16, /19, [dcl.array]/1, /4, [dcl.typedef]/1, /2, [basic.scope.scope]/4, [basic.link]/11; MODEL.md 2.1, 4 and 14;
`Ty.adjustParam` in `Cxx/Syntax/Ast.lean`, `Parse.paramAdjust`, `Parse.arrayElemWhy`, `Parse.fnAliasSuffix`,
`Parse.qualify` in `Cxx/Syntax/Parser.lean`, `Elab.checkZeroBound` in `Cxx/Sema/Elab.lean`).

- `adjustParam_idem`, `adjustParam_array`, `adjustParam_func`, `adjustParam_other`: [dcl.fct]/5's adjustment maps
  "array of T" to "pointer to T" (the array's const, its elements', the pointee's), a function type to a pointer to it, and
  leaves every other type unchanged; adjusting twice is adjusting once; `adjustParam_bound`: the bound plays no part.
- `paramAdjust_plain`, `paramAdjust_typedef_func`: after a parameter's declarator whose tokens do not continue with `[` or
  `(` and whose type is neither an array nor a function type, `paramAdjust` is the identity (the parameter S92's `params`
  and `fnParams` took, where neither of their stops fired, is unchanged, so every earlier program's parameters and logs
  are); a function type through a typedef-name is adjusted.
- `arrayElemWhy_int`, `arrayElemWhy_void`, `arrayElemWhy_ref`, `arrayElemWhy_not_array`: [dcl.array]/4's check of the
  element types before the adjustment.
- `same_adjusted`: the key of a function with a spelled array parameter and the key with its pointer are one function's
  ([basic.scope.scope]/4, `Fun.same`), so `void f(int*);` and `void f(int a[5]) { }` declare one function.
- `fnAliasSuffix_func`: a type alias of a function type (`typedef int F(int);`, `using F = int(int);`) denotes `Ty.func`
  of the return type spelled, with C's language linkage exactly in a linkage-specification.
- `qualify_old`: the decl-specifier-seq's `(const, type)` is S92's (copied as `S92.qualify`) but over a function type,
  where a const is ignored ([dcl.fct]/12).
- `mangle_adjusted_array`, `mangle_adjusted_function`, `mangle_typeid_params`: the Itanium names of function types with
  adjusted parameters are the pointers' (`FvPiE`, `FvPFiiEE`, `FiilE`), as Clang's and GCC's.
- Step 8, function types with a const-qualified return type (`Ty.func`'s last field): `func_const_return_ne` (`const int()` and
  `int()` distinct, [dcl.fct]/1), `fnTy_retConst` (a function's type has its return's const), `mangle_const_return` (`FKivE`). -/
namespace Cxx

theorem adjustParam_array (c : Bool) (e : Ty) (n : Nat) : Ty.adjustParam (.array c e n) = .ptr c e := rfl

theorem adjustParam_func (r : Ty) (ps : List Ty) (cl : Bool) :
    Ty.adjustParam (.func r ps cl rc) = .ptr false (.func r ps cl rc) := rfl

theorem adjustParam_other (t : Ty) (ha : ∀ c e n, t ≠ .array c e n) (hf : ∀ r ps cl rc, t ≠ .func r ps cl rc) :
    Ty.adjustParam t = t := by
  cases t with
  | array c e n => exact absurd rfl (ha c e n)
  | func r ps cl rc => exact absurd rfl (hf r ps cl rc)
  | _ => rfl

theorem adjustParam_idem (t : Ty) : Ty.adjustParam (Ty.adjustParam t) = Ty.adjustParam t := by
  cases t <;> rfl

theorem adjustParam_bound (c : Bool) (e : Ty) (n m : Nat) :
    Ty.adjustParam (.array c e n) = Ty.adjustParam (.array c e m) := rfl

namespace Parse
open Cxx.Lex (Token Tok)

theorem arrayElemWhy_not_array (t : Ty) (h : ∀ c e n, t ≠ .array c e n) : arrayElemWhy t = none := by
  cases t with
  | array c e n => exact absurd rfl (h c e n)
  | _ => rfl

theorem arrayElemWhy_int (c : Bool) (n : Nat) : arrayElemWhy (.array c (.basic .int) n) = none := rfl

theorem arrayElemWhy_void (c : Bool) (n : Nat) :
    arrayElemWhy (.array c (.basic .void) n) = some "the element type of an array shall not be cv void ([dcl.array]/4)" := rfl

theorem arrayElemWhy_ref (c k : Bool) (u : Ty) (rv : Bool) (n : Nat) :
    arrayElemWhy (.array c (.ref k u rv) n) = some "the element type of an array shall not be a reference type ([dcl.array]/4)" := rfl

theorem paramAdjust_plain (st : Lookup.State) (fuel : Nat) (ptr c : Bool) (t : Ty) (ts : List Token)
    (hb : isPunct "[" ts = false) (hp : isPunct "(" ts = false)
    (ha : ∀ k e n, t ≠ .array k e n) (hf : ∀ r ps cl rc, t ≠ .func r ps cl rc) :
    paramAdjust st fuel ptr c t ts = .ok ((c, t, false), ts) := by
  unfold paramAdjust
  simp only [hb, hp, Bool.or_false, Bool.and_false, Bool.false_eq_true, ite_false]
  match ts with
  | [] => cases t <;> first | rfl | exact absurd rfl (ha _ _ _) | exact absurd rfl (hf _ _ _)
  | { tok := .punct "[", .. } :: _ => simp [isPunct] at hb
  | { tok := .punct "(", .. } :: _ => simp [isPunct] at hp
  | x :: rest =>
    cases t with
    | array k e n => exact absurd rfl (ha k e n)
    | func r ps cl rc => exact absurd rfl (hf r ps cl rc)
    | _ => split <;> first | rfl | simp_all [isPunct]

theorem paramAdjust_typedef_func (st : Lookup.State) (fuel : Nat) (c : Bool) (r : Ty) (ps : List Ty) (cl : Bool) (ts : List Token)
    (hb : isPunct "[" ts = false) (hp : isPunct "(" ts = false) :
    paramAdjust st fuel false c (.func r ps cl rc) ts = .ok ((false, .ptr false (.func r ps cl rc), false), ts) := by
  unfold paramAdjust
  simp only [hb, hp, Bool.or_false, Bool.and_false, Bool.false_eq_true, ite_false]
  match ts with
  | [] => rfl
  | { tok := .punct "[", .. } :: _ => simp [isPunct] at hb
  | { tok := .punct "(", .. } :: _ => simp [isPunct] at hp
  | x :: rest => split <;> first | rfl | simp_all [isPunct]

set_option linter.unusedSimpArgs false in
theorem fnAliasSuffix_func (st : Lookup.State) (c : Bool) (t f : Ty) (ts rest : List Token)
    (h : fnAliasSuffix st c t ts = .ok (f, rest)) : ∃ ps, f = .func t ps st.cLink (topConst c t) := by
  unfold fnAliasSuffix at h
  simp only [bind, Except.bind] at h
  split at h
  · simp [fail] at h
  · simp [fail] at h
  · split at h
    · simp at h
    · split at h
      · simp at h
      · rename_i ps _ _
        split at h <;> (try simp [fail] at h)
        split at h <;> (try simp [fail] at h)
        split at h <;> (try simp [fail] at h)
        split at h <;> (try simp [fail] at h)
        split at h <;> (try simp [fail] at h)
        simp [pure, Except.pure] at h
        exact ⟨_, h.1.symm⟩

/-- S92's `qualify`, before [dcl.fct]/12's case (copied from `21bf7aa`). -/
def S92.qualify (c : Bool) (t : Ty) : Bool × Ty :=
  match t with
  | .array .. => (false, if c then constOver t else t)
  | _ => (c, t)

theorem qualify_old (c : Bool) (t : Ty) (hf : ∀ r ps cl rc, t ≠ .func r ps cl rc) : qualify c t = S92.qualify c t := by
  cases t with
  | func r ps cl rc => exact absurd rfl (hf r ps cl rc)
  | _ => rfl

end Parse

theorem same_adjusted (n : String) (c : Bool) (e : Ty) (k : Nat) (cl : Bool) (ns : Option Lookup.NsId) :
    Lookup.Fun.same (.free n [Ty.adjustParam (.array c e k)] cl ns) (.free n [.ptr c e] cl ns) = true := by
  rw [adjustParam_array]
  simp [Lookup.Fun.same]

namespace Mangle

theorem mangle_adjusted_array (C : Ctx) :
    mangle C (.func (.basic .void) [Ty.adjustParam (.array false (.basic .int) 2)] false false) = .ok "FvPiE" := by
  rfl

theorem mangle_adjusted_function (C : Ctx) :
    mangle C (.func (.basic .void) [Ty.adjustParam (.func (.basic .int) [.basic .int] false false)] false false) = .ok "FvPFiiEE" := by
  rfl

theorem mangle_typeid_params (C : Ctx) :
    mangle C (.func (.basic .int) [.basic .int, .basic .long] false false) = .ok "FiilE" := by
  rfl

/-- S93, step 8: a const-qualified return type is `K <type>` in a function type's name (`FKivE`, `PFK1SvE` as Clang 21 and
GCC 16). -/
theorem mangle_const_return (C : Ctx) : mangle C (.func (.basic .int) [] false true) = .ok "FKivE" := by
  rfl

end Mangle

/-- S93, step 8: `const int()` and `int()` are distinct types ([dcl.fct]/1), and a function's type has its return's const. -/
theorem func_const_return_ne (r : Ty) (ps : List Ty) (cl : Bool) : Ty.beq (.func r ps cl true) (.func r ps cl false) = false := by
  simp [Ty.beq]

theorem fnTy_retConst (sig : Elab.FunSig) : sig.fnTy = .func sig.ret sig.params (sig.cLinkage || sig.cSpec) sig.retConst := rfl

end Cxx
