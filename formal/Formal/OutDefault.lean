import Cxx.Translate
/-! Special member functions explicitly defaulted after their first declaration, and deleted definitions that are not members
(S86; [dcl.fct.def.default], [dcl.fct.def.delete]; MODEL.md 3's and 9.2's S86 [D] and [I]). The cheap properties:

- `specialBody_nil`, `specialBody_other`, `freeSpecialBody_other`, `deleteReason_other`, `funDef_plain`: after a declarator whose next
  token is not `=` the parser takes the path it took before S86, whose `FunDef` has neither new field set.
- `methodKey_flags`, `methodKey_ctor`, `methodKey_dtor`: an explicitly-defaulted or deleted definition outside the class names the
  function a `{}` definition names, its declaration's in the class (`Fun.same`'s `FunId`, no new one).
- `copyCtorDef_classes`, `assignDef_classes`: the implicit definitions of a copy constructor and a copy assignment operator defaulted
  outside the class change no class: whether a special member is user-provided, and so `trivialDefault`, `trivialCopy`, `userDtor`
  and `implicitLifetime`, are what the declarations in the class made them at its closing brace.
- and the definition is added for the function, which is defined from there on (`Env.defined`, the constant mode's "undefined at
  the point").
- `selectedOk_deleted`, `selectedOk_plain`: a call selecting a deleted function that is not a member is reported; one selecting
  another is not affected.
- `redeclared_deleted`: a redeclaration keeps the first declaration's deletedness. -/
namespace Cxx

open Parse in
theorem specialBody_nil : specialBody [] = .ok none := rfl

open Parse in
theorem deleteReason_other (t : Lex.Token) (rest : List Lex.Token) (h : t.tok ≠ Lex.Tok.punct "(") :
    deleteReason (t :: rest) = .ok (t :: rest) := by
  cases t with
  | mk tok l o =>
    cases tok <;> try rfl
    case punct p =>
      simp only [deleteReason]
      split <;> first | rfl | simp_all

open Parse in
theorem specialBody_other (t : Lex.Token) (rest : List Lex.Token) (h : t.tok ≠ Lex.Tok.punct "=") :
    specialBody (t :: rest) = .ok none := by
  cases t with
  | mk tok l o =>
    cases tok <;> try rfl
    case punct p =>
      simp only [specialBody]
      split <;> first | rfl | simp_all

open Parse in
theorem freeSpecialBody_other (t : Lex.Token) (rest : List Lex.Token) (h : t.tok ≠ Lex.Tok.punct "=") :
    freeSpecialBody (t :: rest) = .ok none := by
  simp [freeSpecialBody, specialBody_other t rest h, bind, Except.bind, pure, Except.pure]

/-- The `FunDef`s of the paths before S86 are built without the new fields, which are false. -/
theorem funDef_plain (l : Nat) (r : Ty) (n : String) (ps : List Param) (b : Option (List Stmt)) :
    ({ line := l, ret := r, name := n, params := ps, body := b } : FunDef).defaulted = false ∧
    ({ line := l, ret := r, name := n, params := ps, body := b } : FunDef).deleted = false := ⟨rfl, rfl⟩

namespace Elab

theorem methodKey_flags (env : Env) (ci : ClassInfo) (m : MethodDef) (d x : Bool) :
    env.methodKey ci { m with defaulted := d, deleted := x } = env.methodKey ci m := rfl

theorem methodKey_ctor (env : Env) (ci : ClassInfo) (m : MethodDef) (c : CtorInfo) (hd : m.dtor = false) (hc : m.ctor = true)
    (hf : ci.ctors.find? (fun c => c.params == m.params.map (·.ty) && c.user) = some c) :
    env.methodKey ci m = .ok (c.fn, c.constexpr) := by
  simp [Env.methodKey, hd, hc, hf, pure, Except.pure]

theorem methodKey_dtor (env : Env) (ci : ClassInfo) (m : MethodDef) (hd : m.dtor = true) (hu : ci.userDtor = true) :
    env.methodKey ci m = .ok (ci.dtor, ci.dtorConstexpr) := by
  simp [Env.methodKey, hd, hu, pure, Except.pure]

theorem selectedOk_deleted (env : Env) (sig : FunSig) (n : String) (h : sig.deleted = true) :
    env.selectedOk sig n = err env (withReason s!"the function '{n}' is deleted" sig.deleteText) := by
  simp [Env.selectedOk, h]

theorem selectedOk_plain (env : Env) (sig : FunSig) (n : String) (h : sig.deleted = false) :
    env.selectedOk sig n = .ok () := by
  simp [Env.selectedOk, h, pure, Except.pure]

theorem redeclared_deleted (old : FunSig) (d : Bool) (ds : List (Option TExpr)) (ids : List Nat) :
    (old.redeclared d ds ids).deleted = old.deleted := rfl

theorem copyCtorDef_classes (senv : MemberInfo → Lookup.ClassId → Env) (info : ClassInfo) (a : Bool) (l : Nat) (env env' : Env)
    (c : CtorInfo) (h : copyCtorDef senv info a l env c = .ok env') :
    env'.classes = env.classes ∧ env'.defined = c.fn :: env.defined := by
  unfold copyCtorDef at h
  simp only [Env.declareVar, bind, Except.bind, pure, Except.pure] at h
  repeat (split at h <;> try contradiction)
  all_goals (cases h; exact ⟨rfl, rfl⟩)

theorem assignDef_classes (acc : List Lookup.ClassId) (info : ClassInfo) (l : Nat) (env env' : Env) (a : AssignInfo)
    (h : assignDef acc info l env a = .ok env') :
    env'.classes = env.classes ∧ env'.defined = a.fn :: env.defined := by
  unfold assignDef at h
  simp only [Env.declareVar, bind, Except.bind, pure, Except.pure] at h
  cases hb : (env.policy.vbaseAssign == VBaseAssign.once && !info.vinit.isEmpty) <;> simp only [hb, Bool.not_false, Bool.not_true] at h
  all_goals (repeat (split at h <;> try contradiction))
  all_goals (cases h; exact ⟨rfl, rfl⟩)
end Elab
end Cxx
