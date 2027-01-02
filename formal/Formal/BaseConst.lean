import Cxx.Sema.Elab
import Cxx.Sema.Sequencing
/-! Constant evaluation of conversions between pointers to base and derived classes ([conv.ptr]/3,
[expr.static.cast]/10, /2, [expr.const.core]/2, /9, [basic.start.static]/2; MODEL.md 9.2, 14, S46; `Elab.upcastPath`,
`Consts.upcast`, `Consts.downcast`, `constPtr`, `constPath` in `Cxx/Sema/Elab.lean`).

- `upcast_null`, `downcast_null`: the null pointer value converts to the null pointer value either way.
- `constPtr_upcast`, `constPtr_downcast`, `constPtr_downcastRef`: constant evaluation converts the operand's value,
  and the reference downcast is evaluated as the pointer's (as the machine's `.downcastRef`).
- `upcastPath_nil`, `upcastPath_step`: an empty path leaves the subobject; without virtual base classes in the
  program each step appends its base-specifier, so a conversion's path is the operand's with `n` appended
  (`upcastPath_noVirtual`), as `constPath`'s `.base` (S41) appends each step.
- `upcast_target`: a pointer to an object of class `cls` converts to a pointer whose path is `upcastPath`'s.
- `downcast_upcast`: a downcast after an upcast by the same path gives the pointer to the original object back.
- `upcast_past_end`, `upcast_other_type`: a pointer past the end of an object, and a pointer to an object of another
  class, have no converted value (undefined, [conv.ptr]/3, [defns.undefined]; `NotConstant.upcast`).
- `downcast_not_suffix`: a pointer whose path does not end with `n` has no downcast value ([expr.static.cast]/10). -/
namespace Cxx
namespace Elab

theorem upcast_null (consts : Consts) (L : Layouts) (cls : Lookup.ClassId) (n : List Nat) :
    consts.upcast L cls n .null = some .null := rfl

theorem downcast_null (consts : Consts) (L : Layouts) (cls : Lookup.ClassId) (n : List Nat) :
    consts.downcast L cls n .null = some .null := rfl

theorem constPtr_upcast (t : Target) (L : Layouts) (consts : Consts) (cls : Lookup.ClassId) (n : List Nat) (p : TExpr) :
    constPtr t L consts (.upcast cls n p) = (constPtr t L consts p).bind (consts.upcast L cls n) := by
  rw [constPtr]; try rfl

theorem constPtr_downcast (t : Target) (L : Layouts) (consts : Consts) (cls : Lookup.ClassId) (n : List Nat) (p : TExpr) :
    constPtr t L consts (.downcast cls n p) = (constPtr t L consts p).bind (consts.downcast L cls n) := by
  rw [constPtr]; try rfl

theorem constPtr_downcastRef (t : Target) (L : Layouts) (consts : Consts) (cls : Lookup.ClassId) (n : List Nat)
    (p : TExpr) : constPtr t L consts (.downcastRef cls n p) = constPtr t L consts (.downcast cls n p) := by
  rw [constPtr, constPtr]

theorem upcastPath_nil (L : Layouts) (rt : Ty) (cls : Lookup.ClassId) (path : List Nat) :
    upcastPath L rt cls path [] = path := by
  simp [upcastPath]

/-- Without virtual base classes, a step appends its base-specifier and goes on from the base class. -/
theorem upcastPath_step (L : Layouts) (rt : Ty) (cls : Lookup.ClassId) (path : List Nat) (k : Nat) (rest : List Nat)
    (h : L.anyVirtual = false) :
    upcastPath L rt cls path (k :: rest) =
      match (L.cls? cls).bind (·.members[k]?) with
      | some (.classT b) => upcastPath L rt b (path ++ [k]) rest
      | _ => path ++ [k] := by
  rw [upcastPath]
  cases hc : L.cls? cls with
  | none => simp
  | some c => simp [h]; split <;> split <;> simp_all

/-- The class reached from `cls` by the steps `c` (each a member or base class of class type). -/
def clsAfter (L : Layouts) (cls : Lookup.ClassId) : List Nat → Lookup.ClassId
  | [] => cls
  | k :: rest => match (L.cls? cls).bind (·.members[k]?) with
    | some (.classT b) => clsAfter L b rest
    | _ => cls

theorem upcastPath_noVirtual (L : Layouts) (rt : Ty) (h : L.anyVirtual = false) :
    ∀ (n : List Nat) (cls : Lookup.ClassId) (path : List Nat)
      (_ : ∀ c k rest, n = c ++ k :: rest → ∃ b, (L.cls? (clsAfter L cls c)).bind (·.members[k]?) = some (.classT b)),
      upcastPath L rt cls path n = path ++ n
  | [], _, path, _ => by simp [upcastPath]
  | k :: rest, cls, path, hv => by
    obtain ⟨b, hb⟩ := hv [] k rest rfl
    simp only [clsAfter] at hb
    rw [upcastPath_step L rt cls path k rest h, hb]
    simp only
    rw [upcastPath_noVirtual L rt h rest b (path ++ [k]) (fun c k' r e => by
      obtain ⟨b', hb'⟩ := hv (k :: c) k' r (by rw [e]; rfl)
      refine ⟨b', ?_⟩
      simpa [clsAfter, hb] using hb')]
    simp

theorem upcast_target (consts : Consts) (L : Layouts) (cls : Lookup.ClassId) (n : List Nat) (p : CPtr) (loc : CLoc)
    (rt : Ty) (hp : p.target = some loc) (hrt : consts.rootTy loc.root = some rt)
    (hcls : L.typeAt rt loc.path = .classT cls) :
    consts.upcast L cls n p = consts.ptrTo L { loc with path := upcastPath L rt cls loc.path n } := by
  cases p with
  | null => simp [CPtr.target] at hp
  | fn _ => simp [CPtr.target] at hp
  | elem a i m s =>
    simp [Consts.upcast, hp, hrt, hcls]

theorem upcast_past_end (consts : Consts) (L : Layouts) (cls : Lookup.ClassId) (n : List Nat) (a : CLoc) (m : Nat)
    (s : Bool) : consts.upcast L cls n (.elem a m m s) = none := by
  simp [Consts.upcast, CPtr.target]

theorem upcast_other_type (consts : Consts) (L : Layouts) (cls : Lookup.ClassId) (n : List Nat) (p : CPtr) (loc : CLoc)
    (rt : Ty) (hp : p.target = some loc) (hrt : consts.rootTy loc.root = some rt)
    (hcls : L.typeAt rt loc.path ≠ .classT cls) : consts.upcast L cls n p = none := by
  cases p with
  | null => simp [CPtr.target] at hp
  | fn _ => simp [CPtr.target] at hp
  | elem a i m s =>
    simp [Consts.upcast, hp, hrt, hcls]

theorem downcast_not_suffix (consts : Consts) (L : Layouts) (cls : Lookup.ClassId) (n : List Nat) (p : CPtr)
    (loc : CLoc) (hp : p.target = some loc) (h : loc.path.drop (loc.path.length - n.length) ≠ n) :
    consts.downcast L cls n p = none := by
  cases p with
  | null => simp [CPtr.target] at hp
  | fn _ => simp [CPtr.target] at hp
  | elem a i m s =>
    cases hr : consts.rootTy loc.root <;> simp [Consts.downcast, hp, hr, h]

/-- A pointer to a subobject that is not an array element is the pointer to it as the only element of a single-element
array ([expr.add]/4's footnote). -/
theorem ptrTo_single (consts : Consts) (L : Layouts) (l : CLoc) (rt : Ty) (h : l.path ≠ [])
    (hrt : consts.rootTy l.root = some rt) (ha : ∀ c e m, L.typeAt rt l.path.dropLast ≠ .array c e m) :
    consts.ptrTo L l = some (.elem l 0 1 true) := by
  unfold Consts.ptrTo
  obtain ⟨x, hx⟩ : ∃ x, l.path.getLast? = some x := by
    cases hl : l.path.getLast? with
    | none => simp [List.getLast?_eq_none_iff] at hl; exact absurd hl h
    | some x => exact ⟨x, rfl⟩
  rw [hx]
  simp only [hrt]
  show (match L.typeAt rt l.path.dropLast with
        | Ty.array _ _ n => some (CPtr.elem { root := l.root, path := l.path.dropLast } x n false)
        | _ => some (CPtr.elem l 0 1 true)) = some (CPtr.elem l 0 1 true)
  split
  · rename_i c e m hm; exact absurd hm (ha c e m)
  · rfl

/-- A downcast by the path of base-specifiers `n` after the upcast by `n` of a pointer to an object of class `cls`
gives the pointer to that object back, for a path through no virtual base class (`upcastPath` appends it) whose last
step is a base class subobject (the subobject before it is not an array). -/
theorem downcast_upcast (consts : Consts) (L : Layouts) (cls : Lookup.ClassId) (n : List Nat) (p : CPtr) (loc : CLoc)
    (rt : Ty) (hp : p.target = some loc) (hrt : consts.rootTy loc.root = some rt)
    (hcls : L.typeAt rt loc.path = .classT cls) (hpath : upcastPath L rt cls loc.path n = loc.path ++ n)
    (hn : n ≠ []) (ha : ∀ c e m, L.typeAt rt (loc.path ++ n).dropLast ≠ .array c e m) :
    (consts.upcast L cls n p).bind (consts.downcast L cls n) = consts.ptrTo L loc := by
  rw [upcast_target consts L cls n p loc rt hp hrt hcls, hpath]
  have hr : consts.rootTy ({ loc with path := loc.path ++ n } : CLoc).root = some rt := hrt
  rw [ptrTo_single consts L { loc with path := loc.path ++ n } rt (by simp [hn]) hr ha]
  simp [Consts.downcast, CPtr.target, hr, hcls]
  omega

end Elab
end Cxx
