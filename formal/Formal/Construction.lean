import Cxx.Sema.Elab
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
  ranks increase through both. -/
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

end Cxx.Elab.ConstructionProps
