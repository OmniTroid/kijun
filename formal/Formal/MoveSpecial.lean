import Cxx.Eval.Const
/-! Move constructors and move assignment operators, with the implicit move constructor (S91; [class.copy.ctor]/1, /2, /6,
/8, /10, /12, [class.copy.assign]/2, /3, /4, /7, [over.match.funcs.general]/9, [over.ics.rank]/3.2.3): the cheap properties.

- `copyCtorParams_iff`, `moveCtorParams_iff`, `moveAssignParam_iff`: a copy constructor, a move constructor and a move
  assignment operator are recognized exactly by their parameter types (`X&`/`const X&`, `X&&`/`const X&&`), and
  `copy_move_disjoint`: no parameter-type-list is both.
- `implicitMoveDeclared_old`: without a user-declared move constructor or move assignment operator, the implicit move
  assignment operator is declared exactly where S90 declared it (`S90.implicitMoveAssignDeclared`), and the implicit move
  constructor in the same classes (the draft's two lists, /8 and [class.copy.assign]/4, name the same five declarations);
  `implicitMoveDeclared_user`: a user-declared one of the five suppresses both.
- `ctorCands_excluded`, `assignCands_excluded`: a defaulted move constructor or move assignment operator defined as deleted
  is no candidate ([over.match.funcs.general]/9); `ctorCands_user_deleted`: one the program deletes is, if it has the
  arguments' number and is not explicit in a copy-initialization.
- `mapM_ok_mem`, `chooseCtorOf_best_mem`, `chooseCtor_best_cand`, `chooseCtor_not_excluded`: the constructor overload
  resolution selects is a candidate, so never such a deleted defaulted move constructor.
- `compareScs_rvalue_class_better`, `betterFunction_move_copy`: for an xvalue of class `X`, binding `X&&` is better than
  binding `const X&` ([over.ics.rank]/3.2.3), so `X(X&&)` beats `X(const X&)`.
- `throwMovable_not_ident`, `throwMovable_try`: a throw-expression's operand is move-eligible only as an id-expression, and
  not with a try-block's compound-statement between the variable's declaration and it ([expr.prim.id.unqual]/15).
- `copyFrom_inlined`: a selected constructor performed without a definition (a trivial one, `CtorInfo.inlined`: the
  implicit move constructor where /12 makes it trivial, as the trivial copy constructor) copies the cells of the glvalue. -/
namespace Cxx

namespace Elab

theorem copyCtorParams_iff (cty : Ty) (ps : List Ty) :
    copyCtorParams cty ps = true ↔ ∃ c, ps = [.ref c cty false] := by
  constructor
  · intro h
    unfold copyCtorParams at h
    split at h
    · rename_i c t
      exact ⟨c, by simp at h; simp [h]⟩
    · simp at h
  · rintro ⟨c, rfl⟩; simp [copyCtorParams]

theorem moveCtorParams_iff (cty : Ty) (ps : List Ty) :
    moveCtorParams cty ps = true ↔ ∃ c, ps = [.ref c cty true] := by
  constructor
  · intro h
    unfold moveCtorParams at h
    split at h
    · rename_i c t
      exact ⟨c, by simp at h; simp [h]⟩
    · simp at h
  · rintro ⟨c, rfl⟩; simp [moveCtorParams]

theorem moveAssignParam_iff (cty t : Ty) :
    moveAssignParam cty t = true ↔ ∃ c, t = .ref c cty true := by
  constructor
  · intro h
    unfold moveAssignParam at h
    split at h
    · rename_i c u
      exact ⟨c, by simp at h; simp [h]⟩
    · simp at h
  · rintro ⟨c, rfl⟩; simp [moveAssignParam]

theorem copy_move_disjoint (cty : Ty) (ps : List Ty) (h : copyCtorParams cty ps = true) :
    moveCtorParams cty ps = false := by
  obtain ⟨c, rfl⟩ := (copyCtorParams_iff cty ps).mp h
  rfl

end Elab

namespace S90

/-- S90's rule for the implicitly declared move assignment operator (copied from `ed24759`'s `elabClass`): declared unless
the class declares a copy constructor, a copy assignment operator or a destructor. -/
def implicitMoveAssignDeclared (userCopy userCopyAssign userDtor : Bool) : Bool :=
  !(userCopy || userCopyAssign || userDtor)

end S90

namespace Elab

theorem implicitMoveDeclared_old (userCopy userCopyAssign userDtor : Bool) :
    implicitMoveDeclared userCopy false userCopyAssign false userDtor =
      S90.implicitMoveAssignDeclared userCopy userCopyAssign userDtor := by
  cases userCopy <;> cases userCopyAssign <;> cases userDtor <;> rfl

theorem implicitMoveDeclared_user (a b c d e : Bool) (h : (a || b || c || d || e) = true) :
    implicitMoveDeclared a b c d e = false := by
  simp [implicitMoveDeclared, h]

theorem ctorCands_excluded (ci : ClassInfo) (n : Nat) (ctx : InitCtx) (p : CtorInfo × Nat)
    (hp : p ∈ ctorCands ci n ctx) : (p.1.move && p.1.defaulted && p.1.deleted) = false := by
  unfold ctorCands at hp
  have h := (List.mem_filter.mp hp).2
  simp only [Bool.and_eq_true, Bool.not_eq_true'] at h
  exact h.2

theorem ctorCands_user_deleted (ci : ClassInfo) (n : Nat) (ctx : InitCtx) (c : CtorInfo) (k : Nat)
    (hk : ci.ctors[k]? = some c) (hn : c.params.length = n) (he : (ctx != .copy || !c.explicit) = true)
    (hi : c.inh = none) (hd : c.defaulted = false) : (c, k) ∈ ctorCands ci n ctx := by
  unfold ctorCands
  refine List.mem_filter.mpr ⟨?_, ?_⟩
  · exact List.mem_zipIdx_iff_getElem?.mpr hk
  · simp only [hn, he, hi, hd, beq_self_eq_true, Bool.true_and, Option.map_none, Option.getD_none, Bool.and_false,
      Bool.not_false, Bool.and_true]
    simp

theorem assignCands_excluded (ci : ClassInfo) (p : AssignCand × Nat) (hp : p ∈ assignCands ci) :
    (p.1.a.move && p.1.a.defaulted && p.1.a.deleted) = false := by
  unfold assignCands at hp
  obtain ⟨c, k⟩ := p
  have h := (List.mem_filter.mp hp).2
  simp only [Bool.not_eq_true'] at h
  exact h

theorem mapM_ok_mem {α β ε : Type} (f : α → Except ε β) :
    ∀ (l : List α) (r : List β), l.mapM f = .ok r → ∀ y ∈ r, ∃ x ∈ l, f x = .ok y
  | [], r, h, y, hy => by
    simp [List.mapM_nil, pure, Except.pure] at h
    subst h; simp at hy
  | x :: xs, r, h, y, hy => by
    rw [List.mapM_cons] at h
    cases hx : f x with
    | error e => simp [hx, bind, Except.bind] at h
    | ok b =>
      cases hxs : xs.mapM f with
      | error e => simp [hx, hxs, bind, Except.bind] at h
      | ok bs =>
        simp [hx, hxs, bind, Except.bind, pure, Except.pure] at h
        subst h
        rcases List.mem_cons.mp hy with rfl | hy
        · exact ⟨x, List.mem_cons_self, hx⟩
        · obtain ⟨x', hx', hf⟩ := mapM_ok_mem f xs bs hxs y hy
          exact ⟨x', List.mem_cons_of_mem _ hx', hf⟩

theorem chooseCtorOf_best_mem (viable : List (Nat × List Overload.Ics × Option Overload.CtorOrigin)) (k : Nat)
    (h : chooseCtorOf viable = .best k) : ∃ e ∈ viable, e.1 = k := by
  unfold chooseCtorOf at h
  simp only at h
  split at h
  · split at h
    · rename_i k' s hv
      simp only [Choice.best.injEq] at h
      exact ⟨(k', s), List.mem_of_getElem? hv, h⟩
    · simp at h
  · split at h <;> simp at h

/-- The constructor overload resolution selects among a class's constructors is one of its candidates. -/
theorem chooseCtor_best_cand (ci : ClassInfo) (n : Nat) (ctx : InitCtx) (ics : Ty → Nat → Except Err (Option Overload.Ics))
    (k : Nat) (h : chooseCtor ci n ctx ics = .ok (.best k)) : ∃ c, (c, k) ∈ ctorCands ci n ctx := by
  unfold chooseCtor at h
  simp only [bind, Except.bind] at h
  split at h
  · simp at h
  · rename_i tried ht
    simp only [pure, Except.pure, Except.ok.injEq] at h
    obtain ⟨e, he, hek⟩ := chooseCtorOf_best_mem _ k h
    obtain ⟨⟨kk, o, t⟩, ht', hsome⟩ := List.mem_filterMap.mp he
    obtain ⟨⟨c, k'⟩, hc, hf⟩ := mapM_ok_mem _ _ _ ht _ ht'
    cases hs : c.params.zipIdx.mapM (fun (pt, i) => ics pt i) with
    | error e => simp [hs] at hf
    | ok s =>
      simp only [hs, pure, Except.pure, Except.ok.injEq, Prod.mk.injEq] at hf
      obtain ⟨hk, _, _⟩ := hf
      cases o with
      | none => simp at hsome
      | some o =>
        simp only [Option.map_some, Option.some.injEq] at hsome
        subst hsome
        exact ⟨c, by simpa [← hek, ← hk] using hc⟩

/-- [over.match.funcs.general]/9: a defaulted move constructor defined as deleted is never the constructor overload
resolution selects. -/
theorem chooseCtor_not_excluded (ci : ClassInfo) (n : Nat) (ctx : InitCtx)
    (ics : Ty → Nat → Except Err (Option Overload.Ics)) (k : Nat) (c : CtorInfo)
    (h : chooseCtor ci n ctx ics = .ok (.best k)) (hk : ci.ctors[k]? = some c) :
    (c.move && c.defaulted && c.deleted) = false := by
  obtain ⟨c', hc'⟩ := chooseCtor_best_cand ci n ctx ics k h
  have hx := ctorCands_excluded ci n ctx _ hc'
  unfold ctorCands at hc'
  have hz := (List.mem_filter.mp hc').1
  have hget : ci.ctors[k]? = some c' := List.mem_zipIdx_iff_getElem?.mp hz
  rw [hk] at hget
  cases hget
  exact hx

/-- A selected constructor performed without a definition (`CtorInfo.inlined`: a trivial copy or move constructor, the
implicit move constructor where [class.copy.ctor]/12 makes it trivial) copies the cells of the glvalue ([class.copy.ctor]/16
for a union, the subobject of its class's type otherwise). -/
theorem copyFrom_inlined (env : Env) (id : Lookup.ClassId) (ci : ClassInfo) (r : R) (direct : Bool) (k : Nat) (c : CtorInfo)
    (pt : Ty) (hci : env.cls? id = some ci) (hr : r.cat ≠ .prvalue)
    (hch : chooseCtor ci 1 (if direct then .direct else .copy) (fun pt _ => icsArg env pt r) = .ok (.best k))
    (hk : ci.ctors[k]? = some c) (hd : c.deleted = false) (ha : env.ctorAccessOk ci c = true)
    (hp : c.params = [pt]) (hi : c.inh = none) (hl : c.inlined = true) :
    copyFrom env id r direct = (do pure (TExpr.load (.classT id) (← env.asBase (.classT id) r).e)) := by
  have hr' : (r.cat == .prvalue) = false := by
    cases h : r.cat
    · rfl
    · rfl
    · exact absurd h hr
  unfold copyFrom
  simp only [hci, hr', Bool.false_and, Bool.false_eq_true, ite_false, bind, Except.bind]
  rw [hch]
  simp [hk, hd, ha, hp, hi, hl]

/-- [expr.prim.id.unqual]/15 for a throw-expression (S91): an operand that is not an id-expression is not move-eligible, and
nor is one naming a variable declared with a try-block's compound-statement between it and the throw-expression. -/
theorem throwMovable_not_ident (env : Env) (e : Expr) (h : ∀ n r, e ≠ .ident n r) : env.throwMovable e = false := by
  unfold Env.throwMovable
  split
  · rename_i n r; exact absurd rfl (h n r)
  · rfl

theorem throwMovable_try (env : Env) (n : String) (r : Ref) (v : VarInfo) (hb : env.bound r = some v)
    (ht : v.tryLevel ≠ env.tryLevel) : env.throwMovable (.ident n r) = false := by
  simp [Env.throwMovable, hb, ht]

end Elab

namespace Overload

/-- [over.ics.rank]/3.2.3 for a class: binding an rvalue reference to an rvalue is better than binding a reference to
const. -/
theorem compareScs_rvalue_class_better (x : Lookup.ClassId) :
    compareScs { src := .classT x, ref := some { const := false, ty := .classT x, rvalueRef := true, toRvalue := true } }
      { src := .classT x, ref := some { const := true, ty := .classT x, toRvalue := true } } = .better := by
  simp [compareScs, order, ladder, scsRules, properSub, rankRule, rvalueRule, functionRule, qualRule, refRule,
    sourceRule, para4, Scs.rank, Scs.hasConv, Scs.toBase, Scs.toDerived]

/-- So `X(X&&)` is better than `X(const X&)` for an xvalue or prvalue of `X` ([over.match.best.general]/2). -/
theorem betterFunction_move_copy (x : Lookup.ClassId) :
    betterFunction [.std { src := .classT x, ref := some { const := false, ty := .classT x, rvalueRef := true, toRvalue := true } }]
      [.std { src := .classT x, ref := some { const := true, ty := .classT x, toRvalue := true } }] = true := by
  simp [betterFunction, compare, compareScs_rvalue_class_better]

end Overload

end Cxx
