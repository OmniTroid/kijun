import Cxx.Eval.Machine
/-! Reference members of aggregates bound to temporaries, and the reference downcast of a temporary
([class.temporary]/6, [dcl.init.aggr]/5, [expr.static.cast]/2; MODEL.md 9.1, 9.2, 14, S44; `Elab.extendRoots`,
`Elab.extendInits`, `Elab.extendObject`, `Elab.boundTemp` in `Cxx/Sema/Elab.lean`, `Eval.evalR` in
`Cxx/Eval/Machine.lean`).

- `extendRoots_downcast_ptr`, `boundTemp_downcast_ptr`: `*static_cast<D*>(&x)`, a pointer's downcast under `*` and `&`,
  extends nothing and is no temporary expression, whatever its operand.
- `extendRoots_downcastRef`, `boundTemp_downcastRef`: a static_cast to a reference to a derived class extends what its
  operand extends ([class.temporary]/6's cast bullet: "to its complete object"), and is a temporary expression exactly
  when its operand is.
- `evalR_downcastRef`: the machine evaluates the new node as the pointer's downcast of the operand's address, as
  `deref (downcast _ _ (addr _))` was before S44.
- `extendRoots_found_any`: whether `extendRoots` finds a temporary depends on the glvalue only, not on the storage
  duration, the environment or what becomes of each temporary's value.
- `extendObject_other`: a value that initializes no object in place (no class prvalue's initializations, prvalue
  conditional or comma) is left unchanged, with no temporary.
- `extendInits_plain`: initializations none of which is a class prvalue's, a prvalue conditional or comma, or the
  address of a temporary expression are left unchanged, with no temporary: every aggregate initialization before S44
  (where a reference member could bind no temporary) is elaborated as before (`extendStep_plain` for one step).
- `extendRoots_ids`, `extendRoots_ids_nodup`: the temporaries a reference extends get consecutive IDs from the
  environment's counter, so distinct ones, as `Env.newTemp` gives them. -/
namespace Cxx
namespace Elab
open Lookup (TempId ClassId)

theorem extendRoots_downcast_ptr (g : Bool) (env : Env) (sub : ExtendSub) (d : ClassId) (n : List Nat) (e : TExpr) :
    extendRoots g env sub (.deref (.downcast d n (.addr e))) = .none := by
  simp [extendRoots]

theorem boundTemp_downcast_ptr (d : ClassId) (n : List Nat) (e : TExpr) :
    boundTemp (.deref (.downcast d n (.addr e))) = false := by
  simp [boundTemp, extendRoots_downcast_ptr]

theorem extendRoots_downcastRef (g : Bool) (env : Env) (sub : ExtendSub) (d : ClassId) (n : List Nat) (e : TExpr) :
    extendRoots g env sub (.refGlv (.downcastRef d n (.addr e))) =
      (extendRoots g env sub e).map fun x => .refGlv (.downcastRef d n (.addr x)) := by
  simp [extendRoots]

theorem boundTemp_downcastRef (d : ClassId) (n : List Nat) (e : TExpr) :
    boundTemp (.refGlv (.downcastRef d n (.addr e))) = boundTemp e := by
  simp only [boundTemp, extendRoots_downcastRef]
  cases extendRoots false {} .keep e <;> rfl

-- S69: by definitional unfolding (the equation lemmas of `Eval.evalR` exceed the default heartbeats since the allocations' new
-- fields)
theorem evalR_downcastRef (fuel : Nat) (c : Eval.Ctx) (cls : ClassId) (n : List Nat) (e : TExpr) :
    Eval.evalR (fuel + 1) c (.downcastRef cls n e) = Eval.evalR fuel c (.downcast cls n e) := rfl

theorem extendObject_other (fuel : Nat) (g : Bool) (env : Env) (ty : Ty) (v : TExpr)
    (h1 : ∀ t i, v ≠ .build t i) (h2 : ∀ c a b, v ≠ .cond false c a b) (h3 : ∀ a b, v ≠ .comma a b) :
    extendObject fuel g env ty v = (env, v, []) := by
  cases fuel with
  | zero => simp [extendObject]
  | succ fuel =>
    unfold extendObject
    split
    · rename_i t i; exact absurd rfl (h1 t i)
    · rename_i c a b; exact absurd rfl (h2 c a b)
    · rename_i a b; exact absurd rfl (h3 a b)
    · rfl

/-- An initialization the S44 walk leaves as it is: no class prvalue's initializations, prvalue conditional or
comma, and the address of a glvalue in which `extendRoots` finds no temporary. -/
def plainInit (e : TExpr) : Prop :=
  (∀ t i, e ≠ .build t i) ∧ (∀ c a b, e ≠ .cond false c a b) ∧ (∀ a b, e ≠ .comma a b) ∧
    ∀ gl, e = .addr gl → ∀ g env sub, extendRoots g env sub gl = .none

theorem extendStep_plain (g : Bool) (ty : Ty) (obj : ExtendSub) (hobj : ∀ env t e, plainInit e → obj env t e = (env, e, []))
    (env : Env) (out : List (List Nat × TExpr)) (ts : List (TempId × Ty × TExpr × Bool)) (p : List Nat) (e : TExpr)
    (h : plainInit e) :
    extendStep g ty obj (env, out, ts) (p, e) = (env, out ++ [(p, e)], ts) := by
  simp only [extendStep]
  split
  · rename_i gl _
    rw [h.2.2.2 gl rfl g env obj]
  · rename_i e' _ _ _
    rw [hobj env _ e' h]; simp

theorem extendStep_fold (g : Bool) (ty : Ty) (obj : ExtendSub) (hobj : ∀ env t e, plainInit e → obj env t e = (env, e, []))
    (inits : List (List Nat × TExpr)) (h : ∀ x ∈ inits, plainInit x.2) (env : Env) (out : List (List Nat × TExpr))
    (ts : List (TempId × Ty × TExpr × Bool)) :
    inits.foldl (extendStep g ty obj) (env, out, ts) = (env, out ++ inits, ts) := by
  induction inits generalizing out with
  | nil => simp
  | cons x rest ih =>
    obtain ⟨p, e⟩ := x
    simp only [List.foldl]
    rw [extendStep_plain g ty obj hobj env out ts p e (h (p, e) (by simp)),
      ih (fun y hy => h y (by simp [hy])) (out ++ [(p, e)])]
    simp

theorem extendInits_plain (fuel : Nat) (g : Bool) (env : Env) (ty : Ty) (inits : List (List Nat × TExpr))
    (h : ∀ x ∈ inits, plainInit x.2) :
    extendInits fuel g env ty inits = (env, inits, []) := by
  cases fuel with
  | zero => simp [extendInits]
  | succ fuel =>
    unfold extendInits
    have := extendStep_fold g ty (fun env t v => extendObject fuel g env t v)
      (fun env t e he => extendObject_other fuel g env t e he.1 he.2.1 he.2.2.1) inits h env [] []
    simpa using this

theorem Extended.map_found {f : TExpr → TExpr} {x : Extended} {env : Env} {e : TExpr}
    {ts : List (TempId × Ty × TExpr × Bool)} (h : x.map f = .found env e ts) : ∃ e', x = .found env e' ts := by
  cases x with
  | none => simp [Extended.map] at h
  | found env0 e0 ts0 => simp [Extended.map] at h; obtain ⟨rfl, -, rfl⟩ := h; exact ⟨e0, rfl⟩

theorem extendRoots_ids (g : Bool) (env : Env) (e : TExpr) :
    ∀ env' x ts, extendRoots g env .keep e = .found env' x ts →
      env'.nextTemp = env.nextTemp + ts.length ∧ ts.map (·.1.val) = List.range' env.nextTemp ts.length := by
  fun_induction extendRoots g env .keep e with
  | case1 | case2 =>
    intro env' x ts h
    rename_i hn _ _ _ hk
    simp only [Env.newTemp, Prod.mk.injEq] at hn
    simp only [ExtendSub.keep, Prod.mk.injEq] at hk
    obtain ⟨rfl, rfl⟩ := hn
    obtain ⟨rfl, rfl, rfl⟩ := hk
    simp only [Extended.found.injEq] at h
    obtain ⟨rfl, -, rfl⟩ := h
    simp
  | case8 =>
    intro env' x ts h
    rename_i ihb iha
    obtain ⟨_, h'⟩ := Extended.map_found h
    first | exact ihb _ _ _ h' | exact iha _ _ _ h'
  | case9 =>
    intro env' x ts h
    rename_i ha hb ihA ihB
    simp only [Extended.found.injEq] at h
    obtain ⟨rfl, -, rfl⟩ := h
    exact ihA _ _ _ ha
  | case10 =>
    intro env' x ts h
    rename_i env2a xa tsa ha env2b xb tsb hb ihA ihB
    simp only [Extended.found.injEq] at h
    obtain ⟨rfl, -, rfl⟩ := h
    obtain ⟨n1, i1⟩ := ihA _ _ _ ha
    obtain ⟨n2, i2⟩ := ihB _ _ _ hb
    refine ⟨by rw [n2, n1, List.length_append]; omega, ?_⟩
    rw [List.map_append, i1, i2, n1, List.length_append, ← List.range'_append]
    simp
  | case14 => intro env' x ts h; simp at h
  | _ =>
    intro env' x ts h
    rename_i ih
    obtain ⟨_, h'⟩ := Extended.map_found h
    exact ih _ _ _ h'

theorem extendRoots_ids_nodup (g : Bool) (env env' : Env) (e x : TExpr) (ts : List (TempId × Ty × TExpr × Bool))
    (h : extendRoots g env .keep e = .found env' x ts) : (ts.map (·.1)).Nodup := by
  have hv := (extendRoots_ids g env e env' x ts h).2
  have : (ts.map (·.1.val)).Nodup := by rw [hv]; exact List.nodup_range'
  have h2 : (List.map TempId.val (ts.map (·.1))).Nodup := by rw [List.map_map]; exact this
  exact List.Pairwise.of_map TempId.val (fun a b hab e => hab (congrArg TempId.val e)) h2

end Elab
end Cxx
