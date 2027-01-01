import Cxx.Sema.Elab
import Cxx.Eval.Machine
/-! Construction states (MODEL.md 9.1; `CState`, `withStates`, `startSteps`, `stateResets` in
`Cxx/Sema/Elab.lean`): the steps semantic analysis writes into a constructor's list of initializations
and the order of a plan of destruction's states.

- `withStates_sublist`: the steps are only inserted: the list without them (`withDynamic`'s, S14 to
  S18) is a sublist of the list with them.
- `withStates_bases`: the step that records the base class subobjects initialized
  (`CState.basesConstructed`) comes after every base class subobject's initialization and before every
  member's ([class.base.init]/15).
- `withStates_top`: the states the list records for the object itself are, in order, `started` and
  `basesConstructed`, each once; an inline default constructor's list, with its last step, records
  `constructionStates`, in the chain's order (`constructionStates_ranks`).
- `destructionStates_reverse`: a plan of destruction's states are construction's in the reverse order,
  each at the mirrored place ([class.dtor]/13: in the reverse order of construction), and the chain's
  ranks increase through both.
- (S29) Initialization by an inherited constructor ([class.inhctor.init]): `inheritInits_last`, the object's
  construction complete after all its subobjects' (/3); `inheritExpr_plan`, the lists are the class's plan,
  decided at its closing brace without the arguments; `inheritInto_params_first`, the parameters'
  initializations come first, before any part of the object (/1: a single function call);
  `inherit_omitted`, as a base class subobject whose constructor's base class subobject is within a virtual
  base class subobject, no argument is evaluated (/1, the invocation omitted).
- (S32) Default member initializers as full-expressions of their own ([intro.execution]/5): the marks are only
  inserted (`unmarkFull_fullExpr`, `fullExpr_sublist`, `unmarkFull_fullSteps`: without them the lists, those of
  user-provided constructors included, are S31's), only around a default member initializer a constructor uses
  and not aggregate initialization (`memberDefault_dmi`), and the machine runs what they enclose as one item
  (`splitFull_unmarked`, `fullItems_fullExpr`). -/
namespace Cxx.Elab.ConstructionProps

/-- The states a list of initializations records for the object at `path` itself. -/
def topStates (path : List Nat) (l : List (List Nat × TExpr)) : List CState :=
  l.filterMap fun (q, e) => if q == path then (match e with | .setState s [[]] => some s | _ => none) else none

theorem take_insert {α : Type} (ps : List α) (x : α) (n : Nat) (h : n ≤ ps.length) :
    (ps.take n ++ [x] ++ ps.drop n).take n = ps.take n := by
  rw [List.append_assoc, List.take_append_of_le_length (by simp [List.length_take]; omega)]
  simp [List.take_take]

theorem drop_insert {α : Type} (ps : List α) (x : α) (n : Nat) (h : n ≤ ps.length) :
    (ps.take n ++ [x] ++ ps.drop n).drop n = x :: ps.drop n := by
  rw [List.append_assoc, List.drop_append_of_le_length (by simp [List.length_take]; omega)]
  simp

theorem flatten_insert {α : Type} (ps : List (List α)) (x : α) (n : Nat) :
    (ps.take n ++ [[x]] ++ ps.drop n).flatten = (ps.take n).flatten ++ x :: (ps.drop n).flatten := by
  simp

/-- The steps are only inserted: without them the list is S18's (`withDynamic`). -/
theorem withStates_sublist (ci : ClassInfo) (path : List Nat) (parts : List (List (List Nat × TExpr)))
    (vparts : Option (List (List Nat × TExpr))) (h : ci.bases.length ≤ parts.length) :
    (withDynamic ci path parts vparts).Sublist (withStates ci path parts vparts) := by
  unfold withStates
  apply List.Sublist.trans _ (List.sublist_append_right _ _)
  have hf := flatten_insert parts (path, TExpr.setState .basesConstructed [[]]) ci.bases.length
  have hs : parts.flatten.Sublist ((parts.take ci.bases.length).flatten ++
      (path, TExpr.setState .basesConstructed [[]]) :: (parts.drop ci.bases.length).flatten) := by
    have := List.Sublist.append (List.Sublist.refl (parts.take ci.bases.length).flatten)
      (List.sublist_cons_self (path, TExpr.setState .basesConstructed [[]]) (parts.drop ci.bases.length).flatten)
    rwa [← List.flatten_append, List.take_append_drop] at this
  unfold withDynamic
  split
  · simp only [hf]; exact List.Sublist.append (List.Sublist.refl _) hs
  · split
    · exact List.Sublist.cons_cons _ (by simp only [hf]; exact List.Sublist.append (List.Sublist.refl _) hs)
    · rw [take_insert parts _ _ h, drop_insert parts _ _ h]
      simp only [List.flatten_cons, List.singleton_append]
      exact List.Sublist.append_left (List.sublist_cons_self _ _) _

/-- `basesConstructed` comes after every base class subobject's initialization and before every
member's ([class.base.init]/15). -/
theorem withStates_bases (ci : ClassInfo) (path : List Nat) (parts : List (List (List Nat × TExpr)))
    (vparts : Option (List (List Nat × TExpr))) (h : ci.bases.length ≤ parts.length) :
    ∃ pre post, withStates ci path parts vparts = pre ++ (path, .setState .basesConstructed [[]]) :: post ∧
      (∀ x ∈ (parts.take ci.bases.length).flatten, x ∈ pre) ∧ (∀ y ∈ (parts.drop ci.bases.length).flatten, y ∈ post) := by
  unfold withStates withDynamic
  split
  · refine ⟨startSteps path (vparts.getD [] ++ parts.flatten) ++ vparts.getD [] ++ (parts.take ci.bases.length).flatten,
      (parts.drop ci.bases.length).flatten, ?_, ?_, ?_⟩
    · simp [List.append_assoc]
    · intro x hx; simp [hx]
    · intro y hy; exact hy
  · split
    · rename_i hb
      have h0 : ci.bases.length = 0 := by cases hc : ci.bases <;> simp_all
      refine ⟨startSteps path (vparts.getD [] ++ parts.flatten) ++
          (path, .setDynamic ci.id .constructed (ci.owners ++ ci.vowners)) :: vparts.getD [],
        (parts.drop ci.bases.length).flatten, ?_, ?_, ?_⟩
      · simp [h0]
      · intro x hx; simp [h0] at hx
      · intro y hy; exact hy
    · rw [take_insert parts _ _ h, drop_insert parts _ _ h]
      refine ⟨startSteps path (vparts.getD [] ++ parts.flatten) ++
          [(path, .setDynamic ci.id .started (if vparts.isSome then ci.owners ++ ci.vowners else ci.owners))] ++
          vparts.getD [] ++ (parts.take ci.bases.length).flatten ++
          [(path, .setDynamic ci.id .constructed (ci.owners ++ ci.vowners))],
        (parts.drop ci.bases.length).flatten, ?_, ?_, ?_⟩
      · simp [List.append_assoc]
      · intro x hx; simp [hx]
      · intro y hy; exact hy

theorem stateResets_nonempty (path : List Nat) (inits : List (List Nat × TExpr)) :
    ∀ r ∈ stateResets path inits, r ≠ [] := by
  intro r hr
  unfold stateResets at hr
  have := (List.mem_eraseDups.mp hr)
  simp only [List.mem_filterMap] at this
  obtain ⟨⟨q, e⟩, _, he⟩ := this
  split at he
  · rename_i hc
    simp only [Option.some.injEq] at he
    subst he
    simp only [Bool.and_eq_true, decide_eq_true_eq] at hc
    intro h0
    have := congrArg List.length h0
    simp at this
    omega
  · simp at he

theorem topStates_startSteps (path : List Nat) (inits : List (List Nat × TExpr)) :
    topStates path (startSteps path inits) = [.started] := by
  unfold startSteps
  cases hrs : stateResets path inits with
  | nil => simp [topStates]
  | cons r rs =>
    have hr : r ≠ [] := stateResets_nonempty path inits r (by rw [hrs]; simp)
    cases r with
    | nil => exact absurd rfl hr
    | cons k r' => simp [topStates]

theorem topStates_none (path : List Nat) (l : List (List Nat × TExpr)) (h : ∀ x ∈ l, x.1 ≠ path) :
    topStates path l = [] := by
  unfold topStates
  rw [List.filterMap_eq_nil_iff]
  intro x hx
  have := h x hx
  simp [this]

theorem topStates_append (path : List Nat) (a b : List (List Nat × TExpr)) :
    topStates path (a ++ b) = topStates path a ++ topStates path b := List.filterMap_append

theorem topStates_dyn (path q : List Nat) (c : Lookup.ClassId) (p : DynPhase) (qs : List (List Nat))
    (l : List (List Nat × TExpr)) : topStates path ((q, .setDynamic c p qs) :: l) = topStates path l := by
  simp [topStates]

theorem topStates_bases (path : List Nat) (l : List (List Nat × TExpr)) :
    topStates path ((path, .setState .basesConstructed [[]]) :: l) = .basesConstructed :: topStates path l := by
  simp [topStates]

theorem mem_flatten_take {α : Type} {x : α} {ps : List (List α)} {n : Nat} (hx : x ∈ (ps.take n).flatten) :
    x ∈ ps.flatten := by
  obtain ⟨l, hl, hxl⟩ := List.mem_flatten.mp hx
  exact List.mem_flatten.mpr ⟨l, List.mem_of_mem_take hl, hxl⟩

theorem mem_flatten_drop {α : Type} {x : α} {ps : List (List α)} {n : Nat} (hx : x ∈ (ps.drop n).flatten) :
    x ∈ ps.flatten := by
  obtain ⟨l, hl, hxl⟩ := List.mem_flatten.mp hx
  exact List.mem_flatten.mpr ⟨l, List.mem_of_mem_drop hl, hxl⟩

/-- The states recorded for the object itself: `started`, then `basesConstructed`, each once, when the
subobjects' initializations are at other paths. -/
theorem withStates_top (ci : ClassInfo) (path : List Nat) (parts : List (List (List Nat × TExpr)))
    (vparts : Option (List (List Nat × TExpr))) (h : ci.bases.length ≤ parts.length)
    (hp : ∀ x ∈ vparts.getD [] ++ parts.flatten, x.1 ≠ path) :
    topStates path (withStates ci path parts vparts) = [.started, .basesConstructed] := by
  have hv : topStates path (vparts.getD []) = [] := topStates_none _ _ fun x hx => hp x (by simp [hx])
  have ht : topStates path (parts.take ci.bases.length).flatten = [] :=
    topStates_none _ _ fun x hx => hp x (List.mem_append_right _ (mem_flatten_take hx))
  have hd : topStates path (parts.drop ci.bases.length).flatten = [] :=
    topStates_none _ _ fun x hx => hp x (List.mem_append_right _ (mem_flatten_drop hx))
  unfold withStates
  rw [topStates_append, topStates_startSteps]
  unfold withDynamic
  split
  · simp only [flatten_insert, topStates_append, topStates_bases, hv, ht, hd]; rfl
  · split
    · simp only [flatten_insert, topStates_append, topStates_dyn, topStates_bases, hv, ht, hd]; rfl
    · rw [take_insert parts _ _ h, drop_insert parts _ _ h]
      simp only [List.flatten_cons, List.cons_append, topStates_append, topStates_dyn,
        topStates_bases, hv, ht, hd, List.append_nil, List.nil_append]
      simp [topStates]

/-- An inline default constructor's list, which ends with the step after its (empty) body, records the
chain's states of construction in order. -/
theorem inline_top (ci : ClassInfo) (path : List Nat) (parts : List (List (List Nat × TExpr)))
    (vparts : Option (List (List Nat × TExpr))) (h : ci.bases.length ≤ parts.length)
    (hp : ∀ x ∈ vparts.getD [] ++ parts.flatten, x.1 ≠ path) :
    topStates path (withStates ci path parts vparts ++ [(path, .setState .constructed [[]])]) = constructionStates := by
  unfold topStates at *
  rw [List.filterMap_append]
  have := withStates_top ci path parts vparts h hp
  unfold topStates at this
  rw [this]
  simp [constructionStates]

theorem constructionStates_ranks : (constructionStates ++ destructionStates).map CState.rank = [1, 2, 3, 4, 5, 6] := rfl

/-- Destruction's states are construction's in the reverse order, each at the mirrored place. -/
theorem destructionStates_reverse : destructionStates = constructionStates.reverse.map CState.mirror := rfl

/-- Mirroring is an involution on the states of construction and destruction. -/
theorem mirror_mirror (s : CState) : s.mirror.mirror = s := by cases s <;> rfl

end Cxx.Elab.ConstructionProps

namespace Cxx.Elab.ConstructionProps

/-- S20: semantic analysis records a declared object's subobject unconstructed only where its
initializations initialize that subobject by a constructor (`declUnconstructed`). -/
theorem declUnconstructed_byCtor (inits : List (List Nat × TExpr)) (p : List Nat) (h : p ∈ declUnconstructed inits) :
    ∃ e, (p, e) ∈ inits ∧ e.byCtor = true := by
  unfold declUnconstructed at h
  have hm := (List.mem_filter.mp h).1
  obtain ⟨⟨q, e⟩, hx, he⟩ := List.mem_filterMap.mp hm
  by_cases hb : e.byCtor = true
  · simp [hb] at he
    exact ⟨e, he ▸ hx, hb⟩
  · simp [hb] at he

/-- S20: in particular the declared object itself is recorded unconstructed only when a constructor
initializes it as a whole, as for an object with static storage duration (S19's rule, `p == [] && e.byCtor`). -/
theorem declUnconstructed_whole (inits : List (List Nat × TExpr)) (h : [] ∈ declUnconstructed inits) :
    ∃ e, ([], e) ∈ inits ∧ e.byCtor = true :=
  declUnconstructed_byCtor inits [] h

/-- S20: the elements of an array whose elements constructors initialize, in order ([dcl.init.aggr]/2, /8),
get one entry each, in that order. -/
theorem declUnconstructed_elements (n : Nat) (es : Nat → TExpr) (h : ∀ i, (es i).byCtor = true) :
    declUnconstructed ((List.range n).map fun i => ([i], es i)) = (List.range n).map fun i => [i] := by
  unfold declUnconstructed
  rw [List.filterMap_map]
  have hf : (List.range n).filterMap ((fun x : List Nat × TExpr => if x.2.byCtor = true then some x.1 else none) ∘
      fun i => ([i], es i)) = (List.range n).map fun i => [i] := by
    rw [← List.filterMap_eq_map]
    congr 1
    funext i
    simp [h i]
  rw [hf]
  apply List.filter_eq_self.mpr
  intro p hp
  obtain ⟨i, _, rfl⟩ := List.mem_map.mp hp
  simp only [Bool.not_eq_true', List.any_eq_false]
  intro q hq
  obtain ⟨j, _, rfl⟩ := List.mem_map.mp hq
  simp

/-- S20: the step is only inserted: without it the declaration's initializations are S19's. -/
theorem declSteps_sublist (inits : List (List Nat × TExpr)) : inits.Sublist (declSteps inits) := by
  unfold declSteps
  split
  · exact List.Sublist.refl _
  · exact List.sublist_cons_self _ _

/-- S20: a declaration that nothing in it initializes by a constructor is unchanged. -/
theorem declSteps_none (inits : List (List Nat × TExpr)) (h : ∀ x ∈ inits, x.2.byCtor = false) :
    declSteps inits = inits := by
  have : declUnconstructed inits = [] := by
    unfold declUnconstructed
    have : inits.filterMap (fun (x : List Nat × TExpr) => if x.2.byCtor = true then some x.1 else none) = [] := by
      rw [List.filterMap_eq_nil_iff]
      intro x hx
      simp [h x hx]
    rw [this]
    rfl
  unfold declSteps
  rw [this]

/-- [class.inhctor.init]/3: the initialization of an object by an inherited constructor (and of each base class
subobject from which it was inherited, as by its defaulted default constructor) ends with the step that records
the object constructed, after the initializations of all its subobjects. -/
theorem inheritInits_last (env : Env) (fuel : Nat) (d ci : ClassInfo) (path : List Nat) (sub : Bool) (ways : List (List Nat))
    (tgt : List Nat) (call : TExpr) (l : List (List Nat × TExpr))
    (h : inheritInits env fuel d ci path sub ways tgt call = .ok l) :
    l.getLast? = some (path, .setState .constructed [[]]) := by
  unfold inheritInits at h
  split at h
  · simp [err] at h
  · simp only [bind, Except.bind, pure, Except.pure] at h
    split at h
    · simp [err] at h
    · repeat' (first | (split at h) | (simp at h; done))
      all_goals (try simp only [Except.ok.injEq] at h)
      all_goals (try (subst h; simp))
      all_goals (try contradiction)

/-- An initialization by an inherited constructor is the class's plan for it, the same for every use and
decided without the arguments, which are only the call's ([class.inhctor.init]/1). -/
theorem inheritExpr_plan (env : Env) (ci : ClassInfo) (c : CtorInfo) (vs : List TExpr) (o : Seq) (e : TExpr)
    (h : inheritExpr env ci c vs o = .ok e) :
    ∃ i full sub om, c.inh = some i ∧ i.plan = .ok (full, sub, om) ∧ e = .inherit ci.id c.fn vs o om full sub := by
  unfold inheritExpr at h
  split at h
  · simp [err] at h
  · rename_i i hi
    split at h
    · rename_i full sub om hp
      simp only [pure, Except.pure, Except.ok.injEq] at h
      exact ⟨i, full, sub, om, hi, hp, h.symm⟩
    · simp [err] at h

/-- [class.inhctor.init]/1: "the complete initialization is considered to be a single function call; in
particular, unless omitted, the initialization of the inherited constructor's parameters is sequenced before
the initialization of any part of the `D` object": the machine first initializes the parameters, and only then
runs the object's list, on them. (S53: after the constant mode's check, which stopped there; S55: after the constant
mode's check of the invocation, `constCtor`, which does nothing in reference execution.) -/
theorem inheritInto_params_first (fuel : Nat) (c : Cxx.Eval.Ctx) (f : Lookup.FunId) (args : List TExpr) (o : Seq)
    (inits : List (List Nat × TExpr)) (loc : Cxx.Eval.Loc) (fd : TFun) (h : c.prog.def? f = some fd) :
    ∃ k : List Nat → Cxx.Eval.M Unit, Cxx.Eval.inheritInto (fuel + 1) c f args o inits loc =
      (do
        Cxx.Eval.constCtor f loc
        Cxx.Eval.evalParams fuel c o fd args >>= k) ∧
      ∀ ps, ∃ k' : _ → Cxx.Eval.M Unit,
        k ps = Cxx.Eval.attempt (Cxx.Eval.initKnown fuel c (Cxx.Eval.initList fuel { c with inherited := some (fd, ps) } loc inits)) >>= k' :=
  ⟨_, by simp only [Cxx.Eval.inheritInto, h]; rfl, fun _ => ⟨_, rfl⟩⟩

/-- [class.inhctor.init]/1: "the invocation of the inherited constructor, including the evaluation of any
arguments, is omitted if the `B` subobject is not to be initialized as part of the `D` object": as a base class
subobject (`asBase`) with the constructor's base class subobject within a virtual base class subobject
(`omits`), the initialization is that of the second list alone; the arguments are not evaluated. -/
theorem inherit_omitted (fuel : Nat) (c : Cxx.Eval.Ctx) (d : Lookup.ClassId) (f : Lookup.FunId) (args : List TExpr) (o : Seq)
    (full sub : List (List Nat × TExpr)) (loc : Cxx.Eval.Loc) :
    Cxx.Eval.evalInto (fuel + 1) c (.asBase (.inherit d f args o true full sub)) loc =
      Cxx.Eval.initKnown fuel c (Cxx.Eval.initList fuel { c with inherited := none } loc sub) := by
  simp [Cxx.Eval.evalInto]

/-- And otherwise the initialization by the inherited constructor runs, as a most derived object by the first
list. -/
theorem inherit_complete (fuel : Nat) (c : Cxx.Eval.Ctx) (d : Lookup.ClassId) (f : Lookup.FunId) (args : List TExpr) (o : Seq)
    (om : Bool) (full sub : List (List Nat × TExpr)) (loc : Cxx.Eval.Loc) :
    Cxx.Eval.evalInto (fuel + 1) c (.inherit d f args o om full sub) loc = Cxx.Eval.inheritInto fuel c f args o full loc := by
  simp [Cxx.Eval.evalInto]

/-! ### Default member initializers as full-expressions of their own (S32, [intro.execution]/5) -/

/-- An entry that is not a mark of a full-expression. -/
def Unmarked (x : List Nat × TExpr) : Prop := (match x.2 with | .fullStart | .fullEnd => false | _ => true) = true

/-- The marks are only inserted: without them a full-expression's list is its initializations. -/
theorem unmarkFull_fullExpr (path : List Nat) (l : List (List Nat × TExpr)) :
    unmarkFull (fullExpr path l) = unmarkFull l := by
  simp [unmarkFull, fullExpr, List.filter_append]

theorem fullExpr_sublist (path : List Nat) (l : List (List Nat × TExpr)) : l.Sublist (fullExpr path l) := by
  unfold fullExpr
  exact List.Sublist.cons _ (List.sublist_append_left _ _)

/-- A mem-initializer's steps are marked or not, never changed. -/
theorem unmarkFull_fullSteps (path : List Nat) (l : List (List Nat × TExpr)) :
    unmarkFull (fullSteps path l) = unmarkFull l := by
  unfold fullSteps
  split
  · rfl
  · rfl
  · exact unmarkFull_fullExpr path l

/-- A list without marks is its own unmarked list. -/
theorem unmarkFull_unmarked (l : List (List Nat × TExpr)) (h : ∀ x ∈ l, Unmarked x) : unmarkFull l = l := by
  unfold unmarkFull
  rw [List.filter_eq_self]
  intro x hx
  exact h x hx

/-- The marks are only around default member initializers: a member initialized from its default member
initializer is marked as a full-expression of its own exactly when a constructor initializes it, not
aggregate initialization (`copyList`, [dcl.init.aggr]/6), and without the marks it is the initializer's list
rebased as before S32 (S83: the marks of S65 and S83 beside the steps, `TExpr.uninit` and `TExpr.padding`, kept as they are). -/
theorem memberDefault_dmi (env : Env) (fuel : Nat) (ci : ClassInfo) (path : List Nat) (k : Nat) (copyList : Bool)
    (m : MemberInfo) (inits : List (List Nat × TExpr)) (hm : ci.members[k]? = some m) (hv : m.virt = false)
    (ht : m.dmiTemp = false) (hi : m.hasInit = true) (hd : m.dmi = some inits) :
    dmiInits.memberDefault env fuel ci path k copyList =
      let one := inits.map fun (q, e) => (path ++ [k] ++ q, match e with
        | .inThis p x => .inThis (path ++ [k] ++ p) x
        | .fullStart => .fullStart
        | .fullEnd => .fullEnd
        | .uninit t => .uninit t
        | .padding z => .padding z
        | x => .inThis path x)
      .ok (if copyList then one else fullExpr path one) := by
  rw [dmiInits.memberDefault]
  simp [hm, hv, ht, hi, hd]
  rfl

/-- The machine runs what the marks enclose as the full-expression: the initializations up to the end
mark, the rest after it (`Eval.splitFull`), when no full-expression is nested in them. -/
theorem splitFull_unmarked (p : List Nat) (r : List (List Nat × TExpr)) :
    ∀ (l : List (List Nat × TExpr)), (∀ x ∈ l, Unmarked x) → Cxx.Eval.splitFull 0 (l ++ (p, .fullEnd) :: r) = (l, r) := by
  intro l
  induction l with
  | nil => intro; simp [Cxx.Eval.splitFull]
  | cons x xs ih =>
    intro h
    have hx := h x (List.mem_cons_self ..)
    have ih := ih (fun y hy => h y (List.mem_cons_of_mem _ hy))
    obtain ⟨q, e⟩ := x
    unfold Unmarked at hx
    cases e <;> simp_all [Cxx.Eval.splitFull]

/-- And one item of the list it runs as one (`Eval.fullItems`). -/
theorem fullItems_fullExpr (fuel : Nat) (p : List Nat) (l r : List (List Nat × TExpr)) (h : ∀ x ∈ l, Unmarked x) :
    Cxx.Eval.fullItems (fuel + 1) (fullExpr p l ++ r) = fullExpr p l :: Cxx.Eval.fullItems fuel r := by
  have hs := splitFull_unmarked p r l h
  simp only [fullExpr, List.cons_append, List.append_assoc]
  simp only [Cxx.Eval.fullItems, List.nil_append, hs, List.cons_append]

end Cxx.Elab.ConstructionProps
