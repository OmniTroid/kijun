import Cxx.Eval.Const
import Cxx.Syntax.Parser
/-! Pointers and references to functions (S92; [dcl.fct]/1, [dcl.link]/1, [conv.func], [conv.ptr]/2, [over.over],
[over.ics.rank]/3.2.4, [dcl.fct.def.delete]/2, [basic.start.main]/3, [expr.eq]/4, [expr.const.const]/2, Itanium ABI <type>):
the cheap properties.

- `func_beq_iff`: type identity on function types is equality, the language linkage included ([dcl.link]/1: C's and C++'s
  `int(int)` are two types, `func_linkage_ne`).
- `rvalue_func`, `stdSteps_func_identity`, `stdSteps_func_rank`: the function-to-pointer conversion of a function lvalue is a
  prvalue pointer to its type, the same tree, and converting it to that pointer type takes no conversion, an Exact Match.
- `ptrCompatible_func_void`: a pointer to function converts to no pointer to void implicitly ([conv.ptr]/2).
- `ovlSelected_sub`, `ovlSelected_ty`, `ovlSelected_none`: [over.over]'s selection keeps functions of the overload set whose
  type is the target's function type, and none where no function has it (S93: each function once, `mem_ovlDistinct`,
  `mem_ovlDistinct_fold`); `overOver_many` (S93): two or more selected are ill-formed ([over.over]/5).
- `fnDesignator_deleted`, `fnDesignator_main`, `overOver_deleted`: an id-expression designating a deleted function, or
  `main`, is never accepted, also where an overload set's selection chose it.
- `fnDesignator_ok`: otherwise it is the function lvalue whose tree is the pointer to the function.
- `functionRule_example`: /3.2.4 prefers binding an lvalue reference to a function lvalue to binding an rvalue reference.
- `constPtr_fnAddr`, `cmpPtr_fn_self`, `cmpPtr_fn_ne`, `cmpPtr_fn_null`: constant evaluation's value of `&f` is `f`'s pointer,
  equal to itself, unequal to another function's and to the null pointer value.
- `litOfVal_fn`: the folded form of a constant pointer to function is `&f` again.
- `mangle_fnptr`, `mangle_fnref`, `mangle_c_linkage`: `int(*)(int)` is `PFiiE`, `int(&)(int)` `RFiiE`, a C function type
  stops.
- `callResult_fnref`: a call returning a reference to function is a function lvalue ([expr.call]/15).
- `evalR_fnAddr`, `invoke_callPtr_fnAddr`: the machine evaluates a function lvalue and `&f` to the pointer to the function, and a
  call through `&f` is the call of `f` by name. -/
namespace Cxx

theorem func_beq_iff (r r' : Ty) (ps ps' : List Ty) (cl cl' rc rc' : Bool) :
    Ty.beq (.func r ps cl rc) (.func r' ps' cl' rc') = true ↔ Ty.func r ps cl rc = .func r' ps' cl' rc' :=
  Ty.beq_iff _ _

theorem func_linkage_ne (r : Ty) (ps : List Ty) : Ty.beq (.func r ps true false) (.func r ps false false) = false := by
  cases h : Ty.beq (.func r ps true false) (.func r ps false false) with
  | false => rfl
  | true => have := (Ty.beq_iff _ _).1 h; cases this

namespace Elab

theorem rvalue_func (r : R) (a : Ty) (ps : List Ty) (cl rc : Bool) (hc : r.cat = .lvalue) (ht : r.ty = .func a ps cl rc) :
    rvalue r = { e := r.e, ty := .ptr false (.func a ps cl rc), cat := .prvalue } := by
  obtain ⟨e, ty, cat, c, z, b, o⟩ := r
  simp only at hc ht
  subst hc ht
  rfl

theorem stdSteps_func_identity (env : Env) (r : R) (a : Ty) (ps : List Ty) (cl rc : Bool) (hc : r.cat = .lvalue)
    (ht : r.ty = .func a ps cl rc) : stdSteps env (.ptr false (.func a ps cl rc)) r = some [] := by
  have hr := rvalue_func r a ps cl rc hc ht
  unfold stdSteps
  simp [hr]

/-- The sequence of the function-to-pointer conversion alone has Exact Match rank ([over.ics.scs]/3, Table 16: an Lvalue
Transformation). -/
theorem stdSteps_func_rank (src : Ty) : ({ src := src, steps := [] } : Overload.Scs).rank = .exact := rfl

theorem ptrCompatible_func_void (a : Ty) (ps : List Ty) (cl : Bool) :
    ptrCompatible false (.basic .void) false (.func a ps cl rc) = false := by
  simp [ptrCompatible, Overload.qualConv, Overload.decompose]

/-- S93: `ovlDistinct`'s step keeps what it had and adds an element of the list. -/
theorem mem_ovlDistinct_fold (l acc : List FunSig) (sig : FunSig)
    (h : sig ∈ l.foldl (fun acc s => if acc.any (·.fn == s.fn) then acc else acc ++ [s]) acc) : sig ∈ acc ∨ sig ∈ l := by
  induction l generalizing acc with
  | nil => exact .inl h
  | cons x xs ih =>
    rcases ih _ h with h' | h'
    · simp only at h'
      split at h'
      · exact .inl h'
      · rcases List.mem_append.1 h' with h'' | h''
        · exact .inl h''
        · exact .inr (by simp at h''; simp [h''])
    · exact .inr (List.mem_cons_of_mem _ h')

theorem mem_ovlDistinct (l : List FunSig) (sig : FunSig) (h : sig ∈ ovlDistinct l) : sig ∈ l := by
  rcases mem_ovlDistinct_fold l [] sig h with h' | h'
  · simp at h'
  · exact h'

theorem ovlSelected_sub (target : Ty) (sigs : List FunSig) (sig : FunSig) (h : sig ∈ ovlSelected target sigs) :
    sig ∈ sigs := (List.mem_filter.1 (mem_ovlDistinct _ _ h)).1

theorem ovlSelected_ty (target : Ty) (sigs : List FunSig) (sig : FunSig) (h : sig ∈ ovlSelected target sigs) :
    some sig.fnTy = targetFnTy target := by
  have := (List.mem_filter.1 (mem_ovlDistinct _ _ h)).2
  simpa using this

theorem ovlSelected_none (target : Ty) (sigs : List FunSig) (h : ∀ sig ∈ sigs, some sig.fnTy ≠ targetFnTy target) :
    ovlSelected target sigs = [] := by
  unfold ovlSelected
  rw [(List.filter_eq_nil_iff).2 (fun sig hs => by simpa using h sig hs)]
  rfl

/-- S93, [over.over]/5: two or more functions selected make the resolution ill-formed (before, the first was taken). -/
theorem overOver_many (env : Env) (target : Ty) (amp : Bool) (n : String) (sigs : List FunSig) (a b : FunSig)
    (rest : List FunSig) (hs : ovlSelected target sigs = a :: b :: rest) : ∃ e, env.overOver target amp n sigs = .error e := by
  simp only [Env.overOver, hs, err]
  exact ⟨_, rfl⟩

theorem fnDesignator_deleted (env : Env) (sig : FunSig) (n : String) (h : sig.deleted = true) :
    ∃ e, env.fnDesignator sig n = .error e := by
  simp [Env.fnDesignator, Env.selectedOk, h, err, bind, Except.bind]

theorem fnDesignator_main (env : Env) (sig : FunSig) (n : String) (hd : sig.deleted = false) (hm : env.isMain sig.fn = true) :
    ∃ e, env.fnDesignator sig n = .error e := by
  simp [Env.fnDesignator, Env.selectedOk, Env.notMain, hd, hm, err, bind, Except.bind, pure, Except.pure]

theorem fnDesignator_ok (env : Env) (sig : FunSig) (n : String) (hd : sig.deleted = false) (hm : env.isMain sig.fn = false)
    (hc : sig.retConst = false) :
    env.fnDesignator sig n = .ok { e := .fnAddr sig.fn, ty := sig.fnTy, cat := .lvalue } := by
  simp [Env.fnDesignator, Env.selectedOk, Env.notMain, hd, hm, hc, bind, Except.bind, pure, Except.pure]

/-- [dcl.fct.def.delete]/2 through [over.over]: where the selected function is deleted, the resolution is ill-formed. -/
theorem overOver_deleted (env : Env) (target : Ty) (amp : Bool) (n : String) (sigs : List FunSig) (sig : FunSig)
    (hs : ovlSelected target sigs = [sig]) (h : sig.deleted = true) :
    ∃ e, env.overOver target amp n sigs = .error e := by
  obtain ⟨e, he⟩ := fnDesignator_deleted env sig n h
  exact ⟨e, by simp [Env.overOver, hs, he, bind, Except.bind]⟩

theorem callResult_fnref (c : Bool) (a : Ty) (ps : List Ty) (cl rv rc : Bool) (call : TExpr) :
    callResult (.ref c (.func a ps cl rc) rv) rc call = { e := call, ty := .func a ps cl rc, cat := .lvalue } := rfl

theorem constPtr_fnAddr (t : Target) (L : Layouts) (consts : Consts) (f : Lookup.FunId) :
    constPtr t L consts (.fnAddr f) = some (.fn f) := by
  simp [constPtr]

theorem cmpPtr_fn_self (t : Target) (L : Layouts) (consts : Consts) (f : Lookup.FunId) :
    cmpPtr t L consts (.fn f) (.fn f) = .eq := by
  simp [cmpPtr]

theorem cmpPtr_fn_ne (t : Target) (L : Layouts) (consts : Consts) (f g : Lookup.FunId) (h : f ≠ g) :
    cmpPtr t L consts (.fn f) (.fn g) = .ne := by
  simp [cmpPtr, h]

theorem cmpPtr_fn_null (t : Target) (L : Layouts) (consts : Consts) (f : Lookup.FunId) :
    cmpPtr t L consts (.fn f) .null = .ne := by
  simp [cmpPtr]

theorem litOfVal_fn (env : Env) (ty : Ty) (f : Lookup.FunId) : env.litOfVal ty (.ptr (.fn f)) = some (.fnAddr f) := by
  simp [Env.litOfVal]

end Elab

namespace Overload

theorem functionRule_example (f : Ty) (hf : f = .func (.basic .void) [] false false) :
    functionRule { src := f, ref := some { const := false, ty := f, toRvalue := false } }
      { src := f, ref := some { const := false, ty := f, rvalueRef := true, toRvalue := false } } = true := by
  subst hf; rfl

end Overload

namespace Mangle

theorem mangle_fnptr (C : Ctx) : mangle C (.ptr false (.func (.basic .int) [.basic .int] false false)) = .ok "PFiiE" := by
  rfl

theorem mangle_fnref (C : Ctx) : mangle C (.ref false (.func (.basic .int) [.basic .int] false false) false) = .ok "RFiiE" := by
  rfl

theorem mangle_c_linkage (C : Ctx) : (mangle C (.func (.basic .int) [.basic .int] true false)).toOption = none := by
  rfl

end Mangle

end Cxx

namespace Cxx

/-- S92 (MODEL.md 9.1's S92 [D]): a function lvalue and `&f` evaluate to the pointer to the function. -/
theorem evalR_fnAddr (fuel : Nat) (c : Eval.Ctx) (f : Lookup.FunId) :
    Eval.evalR (fuel + 1) c (.fnAddr f) = pure (.fn f) := rfl

/-- S92: a call through `&f` (the pointer to `f`) is the call of `f` by name, the same parameters in the same order
([expr.call]/2: "that function is called"). -/
theorem invoke_callPtr_fnAddr (fuel : Nat) (c : Eval.Ctx) (ft : Ty) (f : Lookup.FunId) (args : List TExpr) (o : Seq)
    (res : Option Eval.Loc) (complete : Bool) :
    Eval.invoke (fuel + 2) c (.callPtr ft (.fnAddr f) args o) res complete =
      Eval.invoke (fuel + 1) c (.call f args o) res complete := rfl

end Cxx
