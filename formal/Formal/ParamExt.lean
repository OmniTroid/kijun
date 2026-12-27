import Formal.AggRef
import Cxx.Sema.Sequencing
/-! The owners of the temporaries bound to reference members of by-value parameters and of the exception object
([class.temporary]/6, [expr.call]/7, [except.throw]/3; MODEL.md 9.1, 14, S45; `Elab.ownedExtends`,
`Env.paramValue`, `numberExtends` in `Cxx/Sema/Elab.lean`, `Sequencing.paramAtEnd`).

- `extendRoots_isFound`: whether `extendRoots` finds a temporary depends on the glvalue only (`hasRoot`), not on
  the storage duration, the environment (`Env.extendsInTree` among it) or what becomes of each temporary's value.
- `extendRoots_found_ne`: what it finds is at least one temporary.
- `extendNil`, `extendObject_nil`: S44's walk of an object's initialization that finds no temporary leaves the
  initialization and the environment as they are.
- `ownedExtends_nil`, `ownedExtends_other`, `ownedExtends_plain`, `paramValue_nil`, `paramValue_other`: so does the
  owner's walk; a parameter's initialization whose walk finds nothing (every one before S45 that did not stop: a
  scalar, a pointer, a constructor's or function's result, an aggregate of plain initializations) is elaborated as
  before, `paramValue` its `pure v`.
- `paramAtEnd_old`, `paramAtEnd_no_ref`, `paramAtEnd_not_class`: the policy's new clause destroys at the end of the
  full-expression every parameter it destroyed there before, and changes nothing for a class without a reference
  member or a type that is not a class.
- `numberExt_owned`, `numberExt_declared`, `numberExt_call`, `numberExt_throw`: the numbering at the end of
  translation gives an `extend` below an argument or a throw-expression's operand the counter's ID and keeps a
  declaration's. -/
namespace Cxx
namespace Elab
open Lookup (TempId ClassId)

def Extended.isFound : Extended → Bool
  | .found .. => true
  | .none => false

theorem Extended.isFound_map (f : TExpr → TExpr) (x : Extended) : (x.map f).isFound = x.isFound := by
  cases x <;> rfl

def hasRoot : TExpr → Bool
  | .temp .. => true
  | .constObj (.temp ..) => true
  | .member _ _ e | .base _ _ e => hasRoot e
  | .deref (.index _ _ (.decay e) _) => hasRoot e
  | .memAccess _ e _ => hasRoot e
  | .comma _ b => hasRoot b
  | .cond true _ a b => hasRoot a || hasRoot b
  | .deref (.dynCastRef _ _ (.addr e)) | .deref (.downcastRef _ _ (.addr e)) => hasRoot e
  | _ => false

theorem extendRoots_isFound (g : Bool) (env : Env) (sub : ExtendSub) (e : TExpr) :
    (extendRoots g env sub e).isFound = hasRoot e := by
  fun_induction extendRoots g env sub e with
  | case13 =>
    unfold hasRoot; split <;> try simp_all [Extended.isFound]
    all_goals (rename_i et f e i h; cases f <;> simp_all)
  | case1 | case2 => simp [Extended.isFound, hasRoot]
  | case8 =>
    rename_i ha iha ihb
    rw [ha] at iha
    rw [Extended.isFound_map, ihb]
    simp [hasRoot, ← iha, Extended.isFound]
  | case9 =>
    rename_i ha hb iha ihb
    rw [ha] at iha; rw [hb] at ihb
    simp [Extended.isFound, hasRoot, ← iha, ← ihb]
  | case10 =>
    rename_i env2a xa tsa ha env2b xb tsb hb iha ihb
    rw [ha] at iha
    simp [Extended.isFound, hasRoot, ← iha]
  | _ =>
    rename_i ih
    simp only [Extended.isFound_map, hasRoot, ih]

theorem extendRoots_found_ne (g : Bool) (env : Env) (sub : ExtendSub) (e : TExpr) :
    ∀ env' x ts, extendRoots g env sub e = .found env' x ts → ts ≠ [] := by
  fun_induction extendRoots g env sub e with
  | case1 | case2 => intro env' x ts h; simp only [Extended.found.injEq] at h; obtain ⟨-, -, rfl⟩ := h; simp
  | case9 =>
    intro env' x ts h
    rename_i ha hb iha ihb
    simp only [Extended.found.injEq] at h; obtain ⟨-, -, rfl⟩ := h
    exact iha _ _ _ ha
  | case10 =>
    intro env' x ts h
    rename_i env2a xa tsa ha env2b xb tsb hb iha ihb
    simp only [Extended.found.injEq] at h; obtain ⟨-, -, rfl⟩ := h
    simp [iha _ _ _ ha]
  | case13 => intro env' x ts h; simp at h
  | case8 =>
    intro env' x ts h
    rename_i ha iha ihb
    obtain ⟨_, h'⟩ := Extended.map_found h
    exact ihb _ _ _ h'
  | _ =>
    intro env' x ts h
    rename_i ih
    obtain ⟨_, h'⟩ := Extended.map_found h
    exact ih _ _ _ h'

/-- A walk of a subobject's value that finds no temporary leaves the value and the environment as they are. -/
def NilKeeps (obj : ExtendSub) : Prop := ∀ env t e, (obj env t e).2.2 = [] → obj env t e = (env, e, [])

theorem extendStep_nil (g : Bool) (ty : Ty) (obj : ExtendSub) (hobj : NilKeeps obj) (env : Env)
    (out : List (List Nat × TExpr)) (ts : List (TempId × Ty × TExpr × Bool)) (pe : List Nat × TExpr)
    (h : (extendStep g ty obj (env, out, ts) pe).2.2 = ts) :
    extendStep g ty obj (env, out, ts) pe = (env, out ++ [pe], ts) := by
  obtain ⟨p, e⟩ := pe
  revert h
  simp only [extendStep]
  split
  · rename_i gl _
    split
    · rename_i env2 gl2 ts2 hf
      intro h
      exact absurd (List.append_right_eq_self.mp h) (extendRoots_found_ne g env obj gl env2 gl2 ts2 hf)
    · intro _; rfl
  · intro h
    simp only at h
    have hn := List.append_right_eq_self.mp h
    rw [hobj _ _ _ hn]; simp

theorem extendStep_grows (g : Bool) (ty : Ty) (obj : ExtendSub) (acc : Env × List (List Nat × TExpr) × List (TempId × Ty × TExpr × Bool))
    (pe : List Nat × TExpr) : ∃ d, (extendStep g ty obj acc pe).2.2 = acc.2.2 ++ d := by
  obtain ⟨env, out, ts⟩ := acc
  obtain ⟨p, e⟩ := pe
  simp only [extendStep]
  split
  · split
    · exact ⟨_, rfl⟩
    · exact ⟨[], by simp⟩
  · exact ⟨_, rfl⟩

theorem extendStep_fold_grows (g : Bool) (ty : Ty) (obj : ExtendSub) (inits : List (List Nat × TExpr)) :
    ∀ acc, ∃ d, (inits.foldl (extendStep g ty obj) acc).2.2 = acc.2.2 ++ d := by
  induction inits with
  | nil => intro acc; exact ⟨[], by simp⟩
  | cons x rest ih =>
    intro acc
    simp only [List.foldl]
    obtain ⟨d1, h1⟩ := extendStep_grows g ty obj acc x
    obtain ⟨d2, h2⟩ := ih (extendStep g ty obj acc x)
    exact ⟨d1 ++ d2, by rw [h2, h1, List.append_assoc]⟩

theorem extendStep_fold_nil (g : Bool) (ty : Ty) (obj : ExtendSub) (hobj : NilKeeps obj) (inits : List (List Nat × TExpr)) :
    ∀ env out ts, (inits.foldl (extendStep g ty obj) (env, out, ts)).2.2 = ts →
      inits.foldl (extendStep g ty obj) (env, out, ts) = (env, out ++ inits, ts) := by
  induction inits with
  | nil => intro env out ts _; simp
  | cons x rest ih =>
    intro env out ts h
    simp only [List.foldl] at h ⊢
    obtain ⟨d1, h1⟩ := extendStep_grows g ty obj (env, out, ts) x
    obtain ⟨d2, h2⟩ := extendStep_fold_grows g ty obj rest (extendStep g ty obj (env, out, ts) x)
    rw [h2, h1] at h
    simp only [List.append_assoc, List.append_right_eq_self, List.append_eq_nil_iff] at h
    have hs : (extendStep g ty obj (env, out, ts) x).2.2 = ts := by rw [h1, h.1]; simp
    rw [extendStep_nil g ty obj hobj env out ts x hs] at h2 ⊢
    rw [ih env (out ++ [x]) ts (by rw [h2, h.2]; simp)]
    simp

theorem extendNil (fuel : Nat) :
    (∀ (g : Bool) (env : Env) (ty : Ty) (v : TExpr),
      (extendObject fuel g env ty v).2.2 = [] → extendObject fuel g env ty v = (env, v, [])) ∧
    (∀ (g : Bool) (env : Env) (ty : Ty) (inits : List (List Nat × TExpr)),
      (extendInits fuel g env ty inits).2.2 = [] → extendInits fuel g env ty inits = (env, inits, [])) := by
  induction fuel with
  | zero => exact ⟨fun _ _ _ _ _ => by simp [extendObject], fun _ _ _ _ _ => by simp [extendInits]⟩
  | succ fuel ih =>
    obtain ⟨ihO, ihI⟩ := ih
    constructor
    · intro g env ty v h
      revert h
      unfold extendObject
      split
      · rename_i t inits
        intro h
        simp only at h ⊢
        rw [ihI g env t inits h]
      · rename_i c a b
        intro h
        simp only [List.append_eq_nil_iff] at h ⊢
        have ha := ihO g env ty a h.1
        rw [ha] at h ⊢
        simp only at h
        rw [ihO g env ty b h.2]
        rfl
      · rename_i a b
        intro h
        simp only at h ⊢
        rw [ihO g env ty b h]
      · intro _; rfl
    · intro g env ty inits h
      unfold extendInits at h ⊢
      have := extendStep_fold_nil g ty _ (fun env t e hn => ihO g env t e hn) inits env [] [] h
      simpa using this

/-- [class.temporary]/6's walk of an object's initialization (S44's `extendObject`) that finds no temporary leaves the
initialization and the environment as they are. -/
theorem extendObject_nil (fuel : Nat) (g : Bool) (env : Env) (ty : Ty) (v : TExpr)
    (h : (extendObject fuel g env ty v).2.2 = []) : extendObject fuel g env ty v = (env, v, []) :=
  (extendNil fuel).1 g env ty v h


/-- S45: the owner's walk (`ownedExtends`) that finds no temporary leaves the initialization as it is. -/
theorem ownedExtends_nil (env : Env) (ty : Ty) (v : TExpr)
    (h : (extendObject 1000 false { env with extendsInTree := true } ty v).2.2 = []) : ownedExtends env ty v = v := by
  simp [ownedExtends, extendObject_nil 1000 false _ ty v h]

/-- A value that initializes no object in place (no class prvalue's initializations, prvalue conditional or comma:
a scalar, a pointer, a constructor's or a function's result) is left unchanged. -/
theorem ownedExtends_other (env : Env) (ty : Ty) (v : TExpr)
    (h1 : ∀ t i, v ≠ .build t i) (h2 : ∀ c a b, v ≠ .cond false c a b) (h3 : ∀ a b, v ≠ .comma a b) :
    ownedExtends env ty v = v := by
  simp [ownedExtends, extendObject_other 1000 false _ ty v h1 h2 h3]

/-- An aggregate initialization none of whose initializations is a class prvalue's, a prvalue conditional or comma,
or the address of a temporary expression (`plainInit`) is left unchanged. -/
theorem ownedExtends_plain (env : Env) (ty t : Ty) (inits : List (List Nat × TExpr)) (h : ∀ x ∈ inits, plainInit x.2) :
    ownedExtends env ty (.build t inits) = .build t inits := by
  simp [ownedExtends, extendObject, extendInits_plain 999 false _ t inits h]

/-- So the argument conversions of every call whose parameter's initialization binds no reference member to a
temporary give the tree they gave before S45 (when `paramValue` was `pure v` or a stop). -/
theorem paramValue_nil (env : Env) (pt : Ty) (v : TExpr)
    (h : (extendObject 1000 false { env with extendsInTree := true } pt v).2.2 = []) : env.paramValue pt v = pure v := by
  simp [Env.paramValue, ownedExtends_nil env pt v h]

theorem paramValue_other (env : Env) (pt : Ty) (v : TExpr)
    (h1 : ∀ t i, v ≠ .build t i) (h2 : ∀ c a b, v ≠ .cond false c a b) (h3 : ∀ a b, v ≠ .comma a b) :
    env.paramValue pt v = pure v := by
  simp [Env.paramValue, ownedExtends_other env pt v h1 h2 h3]

/-- [expr.call]/7, S45's policy: a parameter destroyed at the end of the full-expression before is still, and the
choice is unchanged for every type without a reference member. -/
theorem paramAtEnd_old (p : Policy) (prog : Program) (ty : Ty)
    (h : ∃ id, ty = .classT id ∧ prog.dtors.any (·.cls == id) = true) : Sequencing.paramAtEnd p prog ty = true := by
  obtain ⟨id, rfl, hd⟩ := h
  cases hp : p.paramEnd
  simp [Sequencing.paramAtEnd, hd]

theorem paramAtEnd_no_ref (p : Policy) (prog : Program) (id : ClassId) (h : Sequencing.hasRefMember prog.layouts id = false) :
    Sequencing.paramAtEnd p prog (.classT id) = prog.dtors.any (·.cls == id) := by
  cases hp : p.paramEnd
  simp [Sequencing.paramAtEnd, h]

theorem paramAtEnd_not_class (p : Policy) (prog : Program) (ty : Ty) (h : ∀ id, ty ≠ .classT id) :
    Sequencing.paramAtEnd p prog ty = false := by
  cases hp : p.paramEnd
  cases ty <;> simp_all [Sequencing.paramAtEnd]

/-- `numberExtends`: below an argument or a throw-expression's operand an `extend` gets the counter's ID, a
declaration's keeps its own; an expression with no `extend` keeps its IDs whatever its place. -/
theorem numberExt_owned (f n : Nat) (tmp : TempId) (g : Bool) (t : Ty) (a : TExpr) :
    (TExpr.numberExt true (f + 1) n (.extend tmp g t a)).2 = .extend ⟨n⟩ g t (TExpr.numberExt true f (n + 1) a).2 := by
  simp [TExpr.numberExt]

theorem numberExt_declared (f n : Nat) (tmp : TempId) (g : Bool) (t : Ty) (a : TExpr) :
    (TExpr.numberExt false (f + 1) n (.extend tmp g t a)).2 = .extend tmp g t (TExpr.numberExt false f n a).2 := by
  simp [TExpr.numberExt]

theorem numberExt_call (f n : Nat) (fn : Lookup.FunId) (args : List TExpr) (s : Seq) (own : Bool) :
    TExpr.numberExt own (f + 1) n (.call fn args s) =
      ((numberAll (TExpr.numberExt true f) n args).1, .call fn (numberAll (TExpr.numberExt true f) n args).2 s) := by
  simp [TExpr.numberExt]

theorem numberExt_throw (f n : Nat) (t : Ty) (a : TExpr) (own : Bool) :
    TExpr.numberExt own (f + 1) n (.throwE t a) = ((TExpr.numberExt true f n a).1, .throwE t (TExpr.numberExt true f n a).2) := by
  simp [TExpr.numberExt]

end Elab
end Cxx
