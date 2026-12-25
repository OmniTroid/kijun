import Cxx.Sema.Elab
/-! Virtual functions: the table of final overriders of a class and the steps of construction that
record the dynamic type (MODEL.md 14; `overriderTable`, `withDynamic` in `Cxx/Sema/Elab.lean`).

- `overriderTable_base`: every entry of a base class subobject's table (the entries of each base
  class, their subobjects prefixed with the base's index, `elabClass`) has an entry in the class's
  table, with the same function, declaring class and subobject, so a virtual call of it through any
  base class subobject of an object whose dynamic type is the class finds a final overrider for that
  subobject ([class.virtual]/2, [expr.call]/2).
- `overriderTable_own`: each virtual function the class declares is an entry, its own final
  overrider there ("any virtual function overrides itself").
- `overriderTable_overCls`: each entry's final overrider is a function of the class or the final
  overrider in a base class subobject of one of its virtual functions, so one of the class or of one
  of its base classes (by induction on the lattice of base classes, `overriderTable_chain`).
- `withDynamic_last`, `withDynamic_noBase`: in the initializations a constructor of a dynamic class
  (polymorphic, or with a virtual base class) makes, for a most derived object or a base class
  subobject, the step right before those of its members records the constructor's class as the dynamic
  type in every record of the object, its virtual base class subobjects' included ([class.cdtor]/4),
  after the initializations of the base class subobjects. -/
namespace VirtualProps
open Cxx Cxx.Elab

theorem overriderTable_base (base own : List Virtual) (over : Virtual → Option Virtual) (v : Virtual)
    (h : v ∈ base) : ∃ e ∈ overriderTable base own over, e.fn = v.fn ∧ e.cls = v.cls ∧ e.sub = v.sub := by
  unfold overriderTable
  refine ⟨_, List.mem_append_left _ (List.mem_map_of_mem h), ?_⟩
  cases over v <;> simp

theorem overriderTable_own (base own : List Virtual) (over : Virtual → Option Virtual) (o : Virtual)
    (h : o ∈ own) (self : o.over = o.fn) : ∃ e ∈ overriderTable base own over, e.fn = o.fn ∧ e.over = o.fn :=
  ⟨o, List.mem_append_right _ h, rfl, self⟩

/-- The final overrider of each entry: the class's own (`c`, every own function's class) or one the
base class's table had. -/
theorem overriderTable_overCls (base own : List Virtual) (over : Virtual → Option Virtual) (c : Lookup.ClassId)
    (hown : ∀ o ∈ own, o.overCls = c) (hover : ∀ v m, over v = some m → m ∈ own)
    (e : Virtual) (he : e ∈ overriderTable base own over) :
    e.overCls = c ∨ ∃ v ∈ base, e.overCls = v.overCls := by
  unfold overriderTable at he
  rcases List.mem_append.mp he with h | h
  · obtain ⟨v, hv, rfl⟩ := List.mem_map.mp h
    cases hm : over v with
    | none => exact Or.inr ⟨v, hv, by simp⟩
    | some m => exact Or.inl (by simp [hown m (hover v m hm)])
  · exact Or.inl (hown e h)

/-- If every entry of the base class subobjects' tables has its final overrider in one of a set of
classes (the base classes and their own base classes), every entry of the class's table has it in
the class or in that set. -/
theorem overriderTable_chain (base own : List Virtual) (over : Virtual → Option Virtual) (c : Lookup.ClassId)
    (chain : List Lookup.ClassId) (hbase : ∀ v ∈ base, v.overCls ∈ chain)
    (hown : ∀ o ∈ own, o.overCls = c) (hover : ∀ v m, over v = some m → m ∈ own)
    (e : Virtual) (he : e ∈ overriderTable base own over) : e.overCls ∈ c :: chain := by
  rcases overriderTable_overCls base own over c hown hover e he with h | ⟨v, hv, h⟩
  · simp [h]
  · simp [h, hbase v hv]

/-- The table the class's closing brace makes: `over` finds the overrider among the class's own. -/
theorem find_mem (own : List Virtual) (v m : Virtual) (h : own.find? (·.overrides v) = some m) : m ∈ own :=
  List.mem_of_find?_eq_some h

theorem withDynamic_last (ci : ClassInfo) (path : List Nat) (parts : List (List (List Nat × TExpr)))
    (vparts : Option (List (List Nat × TExpr))) (dyn : ci.layout.dynamic = true) (hb : ci.bases ≠ []) :
    ∃ pre, withDynamic ci path parts vparts =
      pre ++ (path, .setDynamic ci.id .constructed (ci.owners ++ ci.vowners)) :: (parts.drop ci.bases.length).flatten := by
  unfold withDynamic
  have hb' : ci.bases.isEmpty = false := by cases h : ci.bases <;> simp_all
  simp only [dyn, hb', Bool.not_true, Bool.false_eq_true, ↓reduceIte]
  exact ⟨[(path, .setDynamic ci.id .started (if vparts.isSome then ci.owners ++ ci.vowners else ci.owners))] ++
    vparts.getD [] ++ (parts.take ci.bases.length).flatten, by simp⟩

theorem withDynamic_noBase (ci : ClassInfo) (path : List Nat) (parts : List (List (List Nat × TExpr)))
    (vparts : Option (List (List Nat × TExpr))) (dyn : ci.layout.dynamic = true) (hb : ci.bases = []) :
    withDynamic ci path parts vparts =
      (path, .setDynamic ci.id .constructed (ci.owners ++ ci.vowners)) :: vparts.getD [] ++ parts.flatten := by
  unfold withDynamic
  simp [dyn, hb]

end VirtualProps
