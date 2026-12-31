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
- `paramAtEnd_old`, `paramAtEnd_no_ref`, `paramAtEnd_not_class`: under `ParamEnd.itanium` the policy's new clause
  destroys at the end of the full-expression every parameter it destroyed there before, and changes nothing for a
  class without a reference member or a type that is not a class; `paramAtEnd_atExit` (S46): under `ParamEnd.atExit`
  no parameter is destroyed there; `paramAtEnd_default`: the default policy is S45's.
- `numberExt_owned`, `numberExt_declared`, `numberExt_call`, `numberExt_throw`: the numbering at the end of
  translation gives an `extend` below an argument or a throw-expression's operand the counter's ID and keeps a
  declaration's.
- S46: `extendRoots_mark`, `extendMark`, `extendObject_mark`: the walks from two environments that differ only in
  `Env.extendsInTree` give environments that differ only there, trees equal up to the marks (`unmark`) and the same
  temporaries (`eraseTs`); so `ownedExtends_temps`: the owner's walk and `bindsTemp`'s find the same temporaries and
  give the same tree up to the marks, `bindsTemp_owned`: the same answer, and `ownedExtends_old`, `paramValue_old`:
  every argument conversion and exception object's initialization accepted before S45 (where `bindsTemp` was false)
  elaborates to the same tree. -/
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
  | .deref (.index _ _ (.decay _ e) _) => hasRoot e
  | .memAccess _ e _ => hasRoot e
  | .comma _ b => hasRoot b
  | .cond true _ a b => hasRoot a || hasRoot b
  | .refGlv (.dynCastRef _ _ (.addr e)) | .refGlv (.downcastRef _ _ (.addr e)) | .refGlv (.dynCheck _ _ (.addr e)) => hasRoot e
  | _ => false

theorem extendRoots_isFound (g : Bool) (env : Env) (sub : ExtendSub) (e : TExpr) :
    (extendRoots g env sub e).isFound = hasRoot e := by
  fun_induction extendRoots g env sub e with
  | case14 =>
    unfold hasRoot; split <;> try simp_all [Extended.isFound]
    all_goals (rename_i et f aty e i h; cases f <;> first | exact absurd rfl ((h _).1 _ _ _ rfl rfl rfl rfl) | exact absurd rfl ((h _).2 _ _ _ rfl rfl rfl rfl))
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
  | case14 => intro env' x ts h; simp at h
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

/-- [expr.call]/7, S45's policy (`ParamEnd.itanium`): a parameter destroyed at the end of the full-expression before is
still, and the choice is unchanged for every type without a reference member (S46: stated for that choice, the other,
`atExit`, destroying none there). -/
theorem paramAtEnd_old (p : Policy) (prog : Program) (ty : Ty) (hp : p.paramEnd = .itanium)
    (h : ∃ id, ty = .classT id ∧ prog.dtors.any (·.cls == id) = true) : Sequencing.paramAtEnd p prog ty = true := by
  obtain ⟨id, rfl, hd⟩ := h
  simp [Sequencing.paramAtEnd, hp, hd]

theorem paramAtEnd_no_ref (p : Policy) (prog : Program) (id : ClassId) (hp : p.paramEnd = .itanium)
    (h : Sequencing.hasRefMember prog.layouts id = false) :
    Sequencing.paramAtEnd p prog (.classT id) = prog.dtors.any (·.cls == id) := by
  simp [Sequencing.paramAtEnd, hp, h]

theorem paramAtEnd_not_class (p : Policy) (prog : Program) (ty : Ty) (h : ∀ id, ty ≠ .classT id) :
    Sequencing.paramAtEnd p prog ty = false := by
  cases hp : p.paramEnd
  · cases ty <;> simp_all [Sequencing.paramAtEnd]
  · simp [Sequencing.paramAtEnd, hp]

/-- S46: under `ParamEnd.atExit` every parameter is destroyed when its function exits. -/
theorem paramAtEnd_atExit (p : Policy) (prog : Program) (ty : Ty) (hp : p.paramEnd = .atExit) :
    Sequencing.paramAtEnd p prog ty = false := by
  simp [Sequencing.paramAtEnd, hp]

/-- S46: the default policy is S45's choice, so every recorded end of a parameter is as before. -/
theorem paramAtEnd_default (prog : Program) (ty : Ty) :
    Sequencing.paramAtEnd Policy.default prog ty =
      (match ty with
       | .classT id => prog.dtors.any (·.cls == id) || Sequencing.hasRefMember prog.layouts id
       | _ => false) := by
  cases ty <;> rfl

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

/-! Step 1 of S46: the owner's walk does not depend on `Env.extendsInTree`. The trees with and without the marks
differ only by `TExpr.constObj` around `extend` nodes (`unmark` erases them along the shapes the walk produces), and the
temporaries found are the same (`eraseTs`: IDs, types, values up to the marks, whether const objects). -/

mutual
/-- The tree without the marks of const objects the owner's walk puts around `extend` nodes (`Env.extendsInTree`),
along the shapes the walk produces; every other node is left as it is. -/
def unmark : TExpr → TExpr
  | .constObj (.extend tmp g ty v) => .extend tmp g ty (unmark v)
  | .extend tmp g ty v => .extend tmp g ty (unmark v)
  | .member c k e => .member c k (unmark e)
  | .base c k e => .base c k (unmark e)
  | .deref (.index et f (.decay aty e) i) => .deref (.index et f (.decay aty (unmark e)) i)
  | .memAccess y e m => .memAccess y (unmark e) m
  | .comma a b => .comma a (unmark b)
  | .cond c x a b => .cond c x (unmark a) (unmark b)
  | .refGlv (.dynCastRef d c (.addr e)) => .refGlv (.dynCastRef d c (.addr (unmark e)))
  | .refGlv (.downcastRef d n (.addr e)) => .refGlv (.downcastRef d n (.addr (unmark e)))
  | .refGlv (.dynCheck d gl (.addr e)) => .refGlv (.dynCheck d gl (.addr (unmark e)))
  | .addr e => .addr (unmark e)
  | .build t inits => .build t (unmarkInits inits)
  | e => e
def unmarkInits : List (List Nat × TExpr) → List (List Nat × TExpr)
  | [] => []
  | (p, e) :: rest => (p, unmark e) :: unmarkInits rest
end

/-- Two environments that differ at most in `extendsInTree`. -/
def Env.sameBut (e1 e0 : Env) : Prop := { e1 with extendsInTree := false } = { e0 with extendsInTree := false }

theorem Env.sameBut_layouts {e1 e0 : Env} (h : e1.sameBut e0) : e1.layouts = e0.layouts := by
  have h' : ({ e1 with extendsInTree := false } : Env) = { e0 with extendsInTree := false } := h
  have := congrArg (fun e : Env => e.layouts) h'
  exact this

theorem Env.sameBut_newTemp {e1 e0 : Env} (h : e1.sameBut e0) :
    e1.newTemp.2 = e0.newTemp.2 ∧ e1.newTemp.1.sameBut e0.newTemp.1 := by
  have hn : e1.nextTemp = e0.nextTemp := by
    have h' : ({ e1 with extendsInTree := false } : Env) = { e0 with extendsInTree := false } := h
    have := congrArg (fun e : Env => e.nextTemp) h'
    exact this
  refine ⟨by simp [Env.newTemp, hn], ?_⟩
  unfold Env.sameBut at h ⊢
  cases e1; cases e0
  simp only [Env.newTemp, Env.mk.injEq] at h hn ⊢
  simp_all

/-- The temporaries a walk found, their values without the marks. -/
def eraseTs (ts : List (TempId × Ty × TExpr × Bool)) : List (TempId × Ty × TExpr × Bool) :=
  ts.map fun (tmp, ty, v, c) => (tmp, ty, unmark v, c)

/-- Two results of a walk that differ at most in the marks and in the environments' `extendsInTree`. -/
def Rel3 (r1 r0 : Env × TExpr × List (TempId × Ty × TExpr × Bool)) : Prop :=
  r1.1.sameBut r0.1 ∧ unmark r1.2.1 = unmark r0.2.1 ∧ eraseTs r1.2.2 = eraseTs r0.2.2

def SubRel (s : ExtendSub) : Prop := ∀ e1 e0 t v, e1.sameBut e0 → Rel3 (s e1 t v) (s e0 t v)

def ExtRel : Extended → Extended → Prop
  | .none, .none => True
  | .found e1 x1 t1, .found e0 x0 t0 => Rel3 (e1, x1, t1) (e0, x0, t0)
  | _, _ => False

theorem ExtRel.map {x1 x0 : Extended} (f : TExpr → TExpr) (hf : ∀ a b, unmark a = unmark b → unmark (f a) = unmark (f b))
    (h : ExtRel x1 x0) : ExtRel (x1.map f) (x0.map f) := by
  cases x1 <;> cases x0 <;> simp_all [ExtRel, Extended.map, Rel3]
  exact hf _ _ h.2.1

theorem ExtRel.none_right {x : Extended} (h : ExtRel x .none) : x = .none := by
  cases x <;> simp_all [ExtRel]

theorem ExtRel.found_right {x : Extended} {e0 x0 t0} (h : ExtRel x (.found e0 x0 t0)) :
    ∃ e1 x1 t1, x = .found e1 x1 t1 ∧ Rel3 (e1, x1, t1) (e0, x0, t0) := by
  cases x with
  | none => simp [ExtRel] at h
  | found a b c => exact ⟨a, b, c, rfl, h⟩

theorem keep_subRel : SubRel ExtendSub.keep := by
  intro e1 e0 t v h; exact ⟨h, rfl, rfl⟩

/-- The walk of a temporary's value after `newTemp` from two environments that differ at most in the flag. -/
theorem temp_mark (sub : ExtendSub) (hs : SubRel sub) (e1 e0 : Env) (h : e1.sameBut e0) (ty : Ty) (v : TExpr)
    (n0 : Env) (t0 : TempId) (hn0 : e0.newTemp = (n0, t0)) (a0 : Env) (x0 : TExpr) (s0 : List (TempId × Ty × TExpr × Bool))
    (hs0 : sub n0 ty v = (a0, x0, s0)) :
    ∃ a1 x1 s1, e1.newTemp.2 = t0 ∧ sub e1.newTemp.1 ty v = (a1, x1, s1) ∧ a1.sameBut a0 ∧ unmark x1 = unmark x0 ∧
      eraseTs s1 = eraseTs s0 := by
  obtain ⟨ht, hn⟩ := Env.sameBut_newTemp h
  rw [hn0] at ht hn
  obtain ⟨h1, h2, h3⟩ := hs _ _ ty v hn
  rw [hs0] at h1 h2 h3
  exact ⟨_, _, _, ht, rfl, h1, h2, h3⟩

theorem extendRoots_mark (g : Bool) (sub : ExtendSub) (hs : SubRel sub) (e0 : Env) (e : TExpr) :
    ∀ e1, e1.sameBut e0 → ExtRel (extendRoots g e1 sub e) (extendRoots g e0 sub e) := by
  fun_induction extendRoots g e0 sub e with
  | case1 env ty v n0 t0 hn0 a0 x0 s0 hs0 =>
    intro e1 h
    obtain ⟨a1, x1, s1, ht, hs1, h1, h2, h3⟩ := temp_mark sub hs e1 env h ty v n0 t0 hn0 a0 x0 s0 hs0
    simp only [extendRoots]
    rw [show e1.newTemp = (e1.newTemp.1, t0) by rw [← ht]]
    simp only [hs1]
    simp only [ExtRel, Rel3, eraseTs, List.map_cons, unmark] at h3 ⊢
    exact ⟨h1, by rw [h2], by rw [h2, h3]⟩
  | case2 env ty v mark n0 t0 hn0 a0 x0 s0 hs0 =>
    intro e1 h
    obtain ⟨a1, x1, s1, ht, hs1, h1, h2, h3⟩ := temp_mark sub hs e1 env h ty v n0 t0 hn0 a0 x0 s0 hs0
    simp only [extendRoots]
    rw [show e1.newTemp = (e1.newTemp.1, t0) by rw [← ht]]
    simp only [hs1]
    simp only [ExtRel, Rel3, eraseTs, List.map_cons] at h3 ⊢
    refine ⟨h1, ?_, by rw [h2, h3]⟩
    cases e1.extendsInTree <;> cases mark <;> simp [unmark, h2]
  | case8 =>
    rename_i ha iha ihb
    intro e1 h
    have hl := ExtRel.none_right (ha ▸ iha e1 h)
    simp only [extendRoots, hl]
    exact ExtRel.map _ (by intro a b hab; simp [unmark, hab]) (ihb e1 h)
  | case9 =>
    rename_i env1 a' ts1 ha hb iha ihb
    intro e1 h
    obtain ⟨f1, y1, u1, hl, r1, r2, r3⟩ := ExtRel.found_right (ha ▸ iha e1 h)
    have hbl := ExtRel.none_right (hb ▸ ihb f1 r1)
    simp only [extendRoots, hl, hbl]
    simp only [ExtRel, Rel3, unmark] at r2 ⊢
    exact ⟨r1, by rw [r2], r3⟩
  | case10 =>
    rename_i env1 a' ts1 ha env2 b' ts2 hb iha ihb
    intro e1 h
    obtain ⟨f1, y1, u1, hl, r1, r2, r3⟩ := ExtRel.found_right (ha ▸ iha e1 h)
    obtain ⟨f2, z1, w1, hbl, q1, q2, q3⟩ := ExtRel.found_right (hb ▸ ihb f1 r1)
    simp only [extendRoots, hl, hbl]
    simp only [ExtRel, Rel3, unmark, eraseTs, List.map_append] at r2 r3 q3 ⊢
    exact ⟨q1, by rw [r2, q2], by rw [r3, q3]⟩
  | case14 =>
    rename_i e' _ _ _ _ _ _ _ _ _ _ _ _
    intro e1 h
    have hr : hasRoot e' = false := by
      unfold hasRoot; split <;> try simp_all
      all_goals (rename_i et f aty e i h; cases f <;> first | exact absurd rfl ((h _).1 _ _ _ rfl rfl rfl rfl) | exact absurd rfl ((h _).2 _ _ _ rfl rfl rfl rfl))
    have hf := extendRoots_isFound g e1 sub e'
    rw [hr] at hf
    revert hf
    cases extendRoots g e1 sub e' <;> simp [Extended.isFound, ExtRel]
  | _ =>
    rename_i ih
    intro e1 h
    simp only [extendRoots]
    exact ExtRel.map _ (by intro a b hab; simp [unmark, hab]) (ih e1 h)

theorem unmarkInits_append (xs ys : List (List Nat × TExpr)) :
    unmarkInits (xs ++ ys) = unmarkInits xs ++ unmarkInits ys := by
  induction xs with
  | nil => simp [unmarkInits]
  | cons x rest ih => obtain ⟨p, e⟩ := x; simp [unmarkInits, ih]

/-- Two accumulators of `extendInits` that differ at most in the marks and the flag. -/
def AccRel (a1 a0 : Env × List (List Nat × TExpr) × List (TempId × Ty × TExpr × Bool)) : Prop :=
  a1.1.sameBut a0.1 ∧ unmarkInits a1.2.1 = unmarkInits a0.2.1 ∧ eraseTs a1.2.2 = eraseTs a0.2.2

theorem extendStep_mark (g : Bool) (ty : Ty) (obj : ExtendSub) (hobj : SubRel obj)
    (acc1 acc0 : Env × List (List Nat × TExpr) × List (TempId × Ty × TExpr × Bool)) (h : AccRel acc1 acc0)
    (pe : List Nat × TExpr) : AccRel (extendStep g ty obj acc1 pe) (extendStep g ty obj acc0 pe) := by
  obtain ⟨e1, o1, t1⟩ := acc1
  obtain ⟨e0, o0, t0⟩ := acc0
  obtain ⟨p, e⟩ := pe
  obtain ⟨h1, h2, h3⟩ := h
  simp only at h1 h2 h3
  simp only [extendStep]
  rw [Env.sameBut_layouts h1]
  split
  · rename_i gl _
    have hr := extendRoots_mark g obj hobj e0 gl e1 h1
    generalize extendRoots g e1 obj gl = X1 at hr ⊢
    generalize extendRoots g e0 obj gl = X0 at hr ⊢
    cases X1 <;> cases X0 <;> simp only [ExtRel] at hr
    · exact ⟨h1, by rw [unmarkInits_append, unmarkInits_append, h2], h3⟩
    · obtain ⟨r1, r2, r3⟩ := hr
      simp only at r1 r2 r3
      simp only [eraseTs] at h3 r3
      refine ⟨r1, ?_, ?_⟩
      · simp only [unmarkInits_append, unmarkInits, unmark, h2, r2]
      · simp only [eraseTs, List.map_append, h3, r3]
  · rename_i e' _ _ _
    have r := hobj e1 e0 (e0.layouts.typeAt ty p) e' h1
    generalize obj e1 (e0.layouts.typeAt ty p) e' = X1 at r ⊢
    generalize obj e0 (e0.layouts.typeAt ty p) e' = X0 at r ⊢
    obtain ⟨a1, x1, u1⟩ := X1; obtain ⟨a0, x0, u0⟩ := X0
    obtain ⟨r1, r2, r3⟩ := r
    simp only at r1 r2 r3 ⊢
    simp only [eraseTs] at h3 r3
    refine ⟨r1, ?_, ?_⟩
    · simp only [unmarkInits_append, unmarkInits, h2, r2]
    · simp only [eraseTs, List.map_append, h3, r3]

theorem extendStep_fold_mark (g : Bool) (ty : Ty) (obj : ExtendSub) (hobj : SubRel obj)
    (inits : List (List Nat × TExpr)) : ∀ acc1 acc0, AccRel acc1 acc0 →
      AccRel (inits.foldl (extendStep g ty obj) acc1) (inits.foldl (extendStep g ty obj) acc0) := by
  induction inits with
  | nil => intro _ _ h; exact h
  | cons x rest ih => intro a1 a0 h; exact ih _ _ (extendStep_mark g ty obj hobj a1 a0 h x)

theorem extendMark (fuel : Nat) :
    (∀ g, SubRel (fun env t v => extendObject fuel g env t v)) ∧
    (∀ g e1 e0 ty inits, e1.sameBut e0 → AccRel (extendInits fuel g e1 ty inits) (extendInits fuel g e0 ty inits)) := by
  induction fuel with
  | zero =>
    refine ⟨fun g e1 e0 t v h => ?_, fun g e1 e0 ty inits h => ?_⟩
    · simp only [extendObject]; exact ⟨h, rfl, rfl⟩
    · simp only [extendInits]; exact ⟨h, rfl, rfl⟩
  | succ fuel ih =>
    obtain ⟨ihO, ihI⟩ := ih
    refine ⟨fun g e1 e0 t v h => ?_, fun g e1 e0 ty inits h => ?_⟩
    · simp only [extendObject]
      split
      · rename_i t' inits
        have r := ihI g e1 e0 t' inits h
        generalize extendInits fuel g e1 t' inits = X1 at r ⊢
        generalize extendInits fuel g e0 t' inits = X0 at r ⊢
        obtain ⟨a1, x1, u1⟩ := X1; obtain ⟨a0, x0, u0⟩ := X0
        obtain ⟨r1, r2, r3⟩ := r
        simp only at r1 r2 r3 ⊢
        exact ⟨r1, by simp only [unmark]; rw [r2], r3⟩
      · rename_i c a b
        have r := ihO g e1 e0 t a h
        simp only at r
        generalize extendObject fuel g e1 t a = X1 at r ⊢
        generalize extendObject fuel g e0 t a = X0 at r ⊢
        obtain ⟨a1, f1, u1⟩ := X1; obtain ⟨a0, f0, u0⟩ := X0
        obtain ⟨r1, r2, r3⟩ := r
        simp only at r1 r2 r3 ⊢
        have q := ihO g a1 a0 t b r1
        simp only at q
        generalize extendObject fuel g a1 t b = Y1 at q ⊢
        generalize extendObject fuel g a0 t b = Y0 at q ⊢
        obtain ⟨b1, g1, v1⟩ := Y1; obtain ⟨b0, g0, v0⟩ := Y0
        obtain ⟨q1, q2, q3⟩ := q
        simp only at q1 q2 q3 ⊢
        simp only [eraseTs] at r3 q3
        refine ⟨q1, ?_, ?_⟩
        · simp only [unmark, r2, q2]
        · simp only [eraseTs, List.map_append, r3, q3]
      · rename_i a b
        have r := ihO g e1 e0 t b h
        simp only at r
        generalize extendObject fuel g e1 t b = X1 at r ⊢
        generalize extendObject fuel g e0 t b = X0 at r ⊢
        obtain ⟨a1, f1, u1⟩ := X1; obtain ⟨a0, f0, u0⟩ := X0
        obtain ⟨r1, r2, r3⟩ := r
        simp only at r1 r2 r3 ⊢
        exact ⟨r1, by simp only [unmark, r2], r3⟩
      · exact ⟨h, rfl, rfl⟩
    · simp only [extendInits]
      exact extendStep_fold_mark g ty _ (fun e1 e0 t v h => ihO g e1 e0 t v h) inits _ _ ⟨h, rfl, rfl⟩

theorem sameBut_with (env : Env) (b : Bool) : ({ env with extendsInTree := b } : Env).sameBut env := rfl

/-- S45's walk of an object's initialization finds the same temporaries (IDs, types, values up to the marks, whether
const objects) whatever `Env.extendsInTree` is, and gives the same tree up to the marks. -/
theorem extendObject_mark (fuel : Nat) (g : Bool) (env : Env) (ty : Ty) (v : TExpr) (b : Bool) :
    Rel3 (extendObject fuel g { env with extendsInTree := b } ty v) (extendObject fuel g env ty v) :=
  (extendMark fuel).1 g _ env ty v (sameBut_with env b)

/-- `bindsTemp` and the owner's walk (`ownedExtends`) find the same temporaries, so the same answer, whatever the
environment's `extendsInTree`. -/
theorem ownedExtends_temps (env : Env) (ty : Ty) (v : TExpr) :
    eraseTs (extendObject 1000 false { env with extendsInTree := true } ty v).2.2 =
      eraseTs (extendObject 1000 false env ty v).2.2 ∧
    unmark (ownedExtends env ty v) = unmark (extendObject 1000 false env ty v).2.1 :=
  ⟨(extendObject_mark 1000 false env ty v true).2.2, (extendObject_mark 1000 false env ty v true).2.1⟩

theorem bindsTemp_owned (env : Env) (ty : Ty) (v : TExpr) :
    bindsTemp env ty v = !(extendObject 1000 false { env with extendsInTree := true } ty v).2.2.isEmpty := by
  have h := congrArg List.length (ownedExtends_temps env ty v).1
  simp only [eraseTs, List.length_map] at h
  rw [bindsTemp]
  congr 1
  cases h1 : (extendObject 1000 false env ty v).2.2 <;> cases h2 : (extendObject 1000 false { env with extendsInTree := true } ty v).2.2 <;>
    simp_all

/-- Every by-value parameter's initialization and every exception object's that was accepted before S45 (where
`bindsTemp` was false; otherwise it stopped) elaborates to the same tree. -/
theorem ownedExtends_old (env : Env) (ty : Ty) (v : TExpr) (h : bindsTemp env ty v = false) :
    ownedExtends env ty v = v := by
  apply ownedExtends_nil
  rw [bindsTemp_owned] at h
  simpa using h

theorem paramValue_old (env : Env) (pt : Ty) (v : TExpr) (h : bindsTemp env pt v = false) :
    env.paramValue pt v = pure v := by
  simp [Env.paramValue, ownedExtends_old env pt v h]

end Elab
end Cxx
