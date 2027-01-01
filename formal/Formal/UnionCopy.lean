import Cxx.Eval.Const
import Formal.UnionPad
import Formal.PadBits
import Formal.PadZero
/-! A union's copy carries the source's object representation: its padding after a copy (S88; [class.copy.ctor]/15, /16,
[class.copy.assign]/12, /13, [basic.indet]/1; MODEL.md 9.1's S88 [D]). The cheap properties:

- `S87.storePads` (S87's padding step of `storeVal`, copied with S88's arity of `Val.obj`) and `storePads_old`, `storeVal_old`,
  `storeVal_old_scalar`: a value carrying no padding states (`Val.obj _ none`, and every value not of class type) gives S87's padding
  step, and a value not of class type S87's `storeVal`.
- `belowUnion_nil`, `belowUnion_union`, `beginNested_ended`, `beginNested_outside`, `beginNested_plain`: storing a class value begins
  the lifetimes of the objects strictly below its union subobjects ([class.copy.ctor]/16, [class.copy.assign]/13), the entries of
  ended lifetimes elsewhere, outside the object stored, and in a type without unions kept.
- `storePads_plain`: for a type without unions and without bit-fields wider than their type, storing a class value changes no state,
  so `Alloc.pad` and `Alloc.pads` stay as they were.
- `unionPads_source`, `shiftPads_source`: every range a value read from an object carries (and `storeVal` writes, shifted to the
  destination's offset) has, at each byte it covers, the source's padding state there (`padAt`); `unionPads_cover`: every byte of
  an outermost union subobject is covered by one.
- `setPadsAll_run`, `padAt_setPadsAll_in`, `padAt_setPadsAll_out`: after the ranges are written, the destination's padding state at a
  union's byte is the source's (where the machine knows the destination, `padKnown`), and a byte no range covers (outside the unions)
  keeps its state.
- `unionPads_unknown`: where the machine does not know the source's padding (`padKnown` false), every state the value carries is
  opaque, so the destination's union bytes are not known either. (The brief's "`none`" for such a value: S88 carries `some` ranges of
  `opaque` instead, with the same effect on the destination's union bytes and without making its other bytes not known.)
-/
namespace Cxx.Eval

namespace S87
/-- S87's padding step of `storeVal` (S81 to S87), with S88's arity of `Val.obj`: a class value with a union makes the destination's
whole range not known. -/
def storePads (l : Loc) (v : Val) : M Unit := do
  let a ← getAlloc l.alloc
  let t := (← get).target
  let L := (← get).layouts
  match v with
  | .obj _ _ =>
    let ty := L.typeAt a.ty l.path
    let variant := (L.cellVariant 1000 ty).any id
    if variant || hasWideField t L ty then
      let (lo, hi) := subRange t L a.ty l.path
      setPads l.alloc lo hi .opaque
      if !variant then
        for (_, pt, off, fld) in scalarParts t L 1000 [] ty lo do
          if let some (sh, w) := fld then
            let vw := L.valueWidth t pt w
            if vw < w then
              let st := 8 * off + sh
              setPads l.alloc ((st + vw) / 8) ((st + w + 7) / 8) .wideStore
  | _ =>
    match bitFieldOf L a.ty l.path with
    | some (sh, w) =>
      let vw := L.valueWidth t (L.typeAt a.ty l.path) w
      if vw < w then
        let st := 8 * L.offsetOf t a.ty l.path + sh
        setPads l.alloc ((st + vw) / 8) ((st + w + 7) / 8) .wideStore
    | none => pure ()

/-- S87's `storeVal`. -/
def storeVal (l : Loc) (v : Val) : M Unit := do
  storeValRaw l v
  storePads l v
end S87

/-- A value that carries no padding states gives S87's padding step. -/
theorem storePads_old (l : Loc) (v : Val) (h : ∀ cs rs, v ≠ .obj cs (some rs)) : storePads l v = S87.storePads l v := by
  cases v with
  | obj cs ps =>
    cases ps with
    | none => rfl
    | some rs => exact absurd rfl (h cs rs)
  | _ => rfl

/-- And so S87's `storeVal`, but for S88's lifetimes of the objects nested within the unions (`beginNestedAt`, the bug fix). -/
theorem storeVal_old (l : Loc) (v : Val) (h : ∀ cs rs, v ≠ .obj cs (some rs)) :
    storeVal l v = (do storeValRaw l v; beginNestedAt l v; S87.storePads l v) := by
  show (do storeValRaw l v; beginNestedAt l v; storePads l v : M Unit) = _
  rw [storePads_old l v h]

/-- Without a `beginNestedAt` step (a value not of class type), S87's `storeVal` itself. -/
theorem storeVal_old_scalar (l : Loc) (v : Val) (h : ∀ cs ps, v ≠ .obj cs ps) : storeVal l v = S87.storeVal l v := by
  cases v with
  | obj cs ps => exact absurd rfl (h cs ps)
  | _ => rfl

/-- A path with no steps below the object is below none of its unions. -/
theorem belowUnion_nil (L : Layouts) (ty : Ty) : belowUnion L ty [] = false := rfl

/-- A step from a union is below it. -/
theorem belowUnion_union (L : Layouts) (id : Lookup.ClassId) (c : ClassLayout) (k : Nat) (rest : List Nat)
    (hc : L.cls? id = some c) (hu : c.isUnion = true) : belowUnion L (.classT id) (k :: rest) = true := by
  simp [belowUnion, hc, hu]

/-- The entries `beginNested` removes are strictly below a union subobject of the value stored; every other entry stays. -/
theorem beginNested_ended (L : Layouts) (a : Alloc) (p q : List Nat) (ty : Ty) :
    q ∈ (beginNested L a p ty).ended ↔ q ∈ a.ended ∧ (!(p.isPrefixOf q && belowUnion L ty (q.drop p.length))) = true := by
  simp only [beginNested, List.mem_filter]

/-- Outside the object stored, nothing changes. -/
theorem beginNested_outside (L : Layouts) (a : Alloc) (p q : List Nat) (ty : Ty) (hq : q ∈ a.ended) (hp : p.isPrefixOf q = false) :
    q ∈ (beginNested L a p ty).ended :=
  (beginNested_ended L a p q ty).mpr ⟨hq, by rw [hp]; rfl⟩

/-- For a type without unions below it nothing changes (every path is below no union). -/
theorem beginNested_plain (L : Layouts) (a : Alloc) (p : List Nat) (ty : Ty)
    (h : ∀ rest, belowUnion L ty rest = false) : beginNested L a p ty = a := by
  cases a
  simp [beginNested, h]


/-- For a type without unions and without bit-fields wider than their type, storing a class value changes no state: the padding
state (`Alloc.pad`, `Alloc.pads`) of the destination stays as it was. -/
theorem storePads_plain (l : Loc) (cs : List (Option Val)) (ps : Option (List (Nat × Nat × Repr.Pad))) (s : State) (a : Alloc)
    (ha : s.allocs[l.alloc]? = some a)
    (hv : (s.layouts.cellVariant 1000 (s.layouts.typeAt a.ty l.path)).any id = false)
    (hw : hasWideField s.target s.layouts (s.layouts.typeAt a.ty l.path) = false) :
    (storePads l (.obj cs ps)).run s = .ok () s := by
  have hv' : ¬ (true ∈ s.layouts.cellVariant 1000 (s.layouts.typeAt a.ty l.path)) := by
    intro hm
    have := (List.any_eq_true (p := id)).mpr ⟨true, hm, rfl⟩
    rw [hv] at this; cases this
  simp [storePads, hv', getAlloc, ha, hw, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure, EStateM.pure,
    EStateM.run]

/-- Every range `coalescePads` gives has, at each byte it covers, its state in the list. -/
theorem coalescePads_state (per : List (Nat × Repr.Pad)) :
    ∀ r ∈ coalescePads per, ∀ y, r.1 ≤ y → y < r.2.1 → (y, r.2.2) ∈ per := by
  induction per with
  | nil => intro r h; simp [coalescePads] at h
  | cons hd rest ih =>
    obtain ⟨x0, p0⟩ := hd
    intro r hr y h1 h2
    unfold coalescePads at hr
    cases hc : coalescePads rest with
    | nil =>
      rw [hc] at hr
      simp only [List.mem_singleton] at hr
      subst hr
      simp only at h1 h2
      rw [show y = x0 by omega]; simp
    | cons q more =>
      obtain ⟨lo, hi, q0⟩ := q
      rw [hc] at hr
      simp only at hr
      split at hr
      · rename_i hj
        simp only [Bool.and_eq_true, beq_iff_eq] at hj
        obtain ⟨hlo, hq⟩ := hj
        simp only [List.mem_cons] at hr
        rcases hr with hr | hr
        · subst hr
          simp only at h1 h2 ⊢
          by_cases hy : y = x0
          · subst hy; simp
          · have := ih (lo, hi, q0) (by rw [hc]; simp) y (by simp only; omega) (by simpa using h2)
            simp only at this
            rw [← hq]
            exact List.mem_cons_of_mem _ this
        · exact List.mem_cons_of_mem _ (ih r (by rw [hc]; exact List.mem_cons_of_mem _ hr) y h1 h2)
      · simp only [List.mem_cons] at hr
        rcases hr with hr | hr | hr
        · subst hr
          simp only at h1 h2 ⊢
          rw [show y = x0 by omega]; simp
        · subst hr
          exact List.mem_cons_of_mem _ (ih (lo, hi, q0) (by rw [hc]; simp) y h1 h2)
        · exact List.mem_cons_of_mem _ (ih r (by rw [hc]; exact List.mem_cons_of_mem _ hr) y h1 h2)

/-- Every range a value read from the object at byte `slo` of allocation `a` carries has, at each byte it covers (by offsets from
the object's first byte), the source's padding state there. -/
theorem unionPads_source (t : Target) (L : Layouts) (a : Alloc) (ty : Ty) (slo : Nat) (rs : List (Nat × Nat × Repr.Pad))
    (h : unionPads t L a ty slo = some rs) : ∀ r ∈ rs, ∀ y, r.1 ≤ y → y < r.2.1 → r.2.2 = padAt a (slo + y) := by
  unfold unionPads at h
  dsimp only at h
  split at h
  · cases h
  · simp only [Option.some.injEq] at h
    subst h
    intro r hr y h1 h2
    simp only [List.mem_flatMap] at hr
    obtain ⟨⟨ul, uh⟩, _, hr⟩ := hr
    have hm := coalescePads_state _ r hr y h1 h2
    simp only [List.mem_map, List.mem_range] at hm
    obtain ⟨k, _, hk⟩ := hm
    simp only [Prod.mk.injEq] at hk
    obtain ⟨hk1, hk2⟩ := hk
    rw [← hk2, ← hk1]
    congr 1; omega

/-- Every byte of an outermost union subobject is covered by a range the value carries. -/
theorem unionPads_cover (t : Target) (L : Layouts) (a : Alloc) (ty : Ty) (slo : Nat) (rs : List (Nat × Nat × Repr.Pad))
    (h : unionPads t L a ty slo = some rs) (ul uh x : Nat) (hu : (ul, uh) ∈ unionRanges t L 1000 ty 0) (h1 : ul ≤ x)
    (h2 : x < uh) : ∃ r ∈ rs, r.1 ≤ x ∧ x < r.2.1 := by
  unfold unionPads at h
  dsimp only at h
  split at h
  · cases h
  · simp only [Option.some.injEq] at h
    subst h
    have hin : (x, padAt a (slo + x)) ∈ (List.range (uh - ul)).map fun k => (ul + k, padAt a (slo + ul + k)) := by
      simp only [List.mem_map, List.mem_range]
      exact ⟨x - ul, by omega, by simp only [Prod.mk.injEq]; constructor <;> (try congr 1) <;> omega⟩
    obtain ⟨r, hr, hr1, hr2, _⟩ := coalescePads_cover _ _ _ hin
    exact ⟨r, List.mem_flatMap.mpr ⟨(ul, uh), hu, hr⟩, hr1, hr2⟩

/-- Shifted to the destination's offset `lo`, each range has at each byte `lo + y` the source's state at `slo + y`. -/
theorem shiftPads_source (t : Target) (L : Layouts) (a : Alloc) (ty : Ty) (slo lo : Nat) (rs : List (Nat × Nat × Repr.Pad))
    (h : unionPads t L a ty slo = some rs) :
    ∀ r ∈ shiftPads lo rs, ∀ y, r.1 ≤ lo + y → lo + y < r.2.1 → r.2.2 = padAt a (slo + y) := by
  intro r hr y h1 h2
  simp only [shiftPads, List.mem_map] at hr
  obtain ⟨⟨x0, y0, p⟩, hm, he⟩ := hr
  subst he
  simp only at h1 h2 ⊢
  exact unionPads_source t L a ty slo rs h (x0, y0, p) hm y (by simp only; omega) (by simp only; omega)

/-- Where the machine does not know the source's padding state, every state the value carries is opaque. -/
theorem unionPads_unknown (t : Target) (L : Layouts) (a : Alloc) (ty : Ty) (slo : Nat) (rs : List (Nat × Nat × Repr.Pad))
    (h : unionPads t L a ty slo = some rs) (hk : padKnown a = false) : ∀ r ∈ rs, r.1 < r.2.1 → r.2.2 = .opaque := by
  intro r hr hlt
  rw [unionPads_source t L a ty slo rs h r hr r.1 (Nat.le_refl _) hlt]
  exact padAt_unknown a _ hk

/-- The ranges `unionPads` gives are nonempty, and so are they shifted. -/
theorem unionPads_lt (t : Target) (L : Layouts) (a : Alloc) (ty : Ty) (slo lo : Nat) (rs : List (Nat × Nat × Repr.Pad))
    (h : unionPads t L a ty slo = some rs) : ∀ r ∈ shiftPads lo rs, r.1 < r.2.1 := by
  unfold unionPads at h
  dsimp only at h
  split at h
  · cases h
  · simp only [Option.some.injEq] at h
    subst h
    intro r hr
    simp only [shiftPads, List.mem_map, List.mem_flatMap] at hr
    obtain ⟨⟨x0, y0, p⟩, ⟨_, _, hm⟩, he⟩ := hr
    subst he
    have := coalescePads_lt _ _ hm
    simp only at this ⊢
    omega

/-- `setPadsAll` of nonempty ranges pushes them, the latest first, before the allocation's ranges. -/
theorem setPadsAll_run (i : Nat) : ∀ (rs : List (Nat × Nat × Repr.Pad)) (s : State) (al : Alloc),
    s.allocs[i]? = some al → (∀ r ∈ rs, r.1 < r.2.1) →
    (setPadsAll i rs).run s = .ok () { s with allocs := s.allocs.set! i { al with pads := rs.reverse ++ al.pads } }
  | [], s, al, h, _ => by
    have hi : i < s.allocs.size := by
      rcases Nat.lt_or_ge i s.allocs.size with hlt | hge
      · exact hlt
      · simp [Array.getElem?_eq_none hge] at h
    have : s.allocs.set! i al = s.allocs := by
      have hal : s.allocs[i] = al := by simpa [Array.getElem?_eq_getElem hi] using h
      rw [← hal]; simp [Array.set!, Array.setIfInBounds, hi]
    have e1 : ({ al with pads := ([] : List (Nat × Nat × Repr.Pad)).reverse ++ al.pads } : Alloc) = al := rfl
    rw [e1, this]; rfl
  | (l, hh, p) :: rest, s, al, h, hlt => by
    have hi : i < s.allocs.size := by
      rcases Nat.lt_or_ge i s.allocs.size with hlt | hge
      · exact hlt
      · simp [Array.getElem?_eq_none hge] at h
    have h0 : l < hh := hlt (l, hh, p) (by simp)
    have hs := setPads_spec i l hh p s al h h0
    let s1 : State := { s with allocs := s.allocs.set! i { al with pads := (l, hh, p) :: al.pads } }
    have h1 : s1.allocs[i]? = some { al with pads := (l, hh, p) :: al.pads } := by
      simp [s1, Array.set!, Array.setIfInBounds, hi]
    have ih := setPadsAll_run i rest s1 _ h1 (fun r hr => hlt r (List.mem_cons_of_mem _ hr))
    show (do setPads i l hh p; setPadsAll i rest : M Unit).run s = _
    simp only [EStateM.run] at hs ih ⊢
    simp only [bind, EStateM.bind, hs, ih, s1]
    congr 2
    simp [Array.set!, Array.setIfInBounds, hi, List.reverse_cons]

/-- After the ranges are written, a byte a range covers has the state the covering ranges all have (where the machine knows the
destination). -/
theorem padAt_setPadsAll_in (al : Alloc) (rs : List (Nat × Nat × Repr.Pad)) (x : Nat) (q : Repr.Pad) (hk : padKnown al = true)
    (hc : ∃ r ∈ rs, r.1 ≤ x ∧ x < r.2.1) (hq : ∀ r ∈ rs, r.1 ≤ x → x < r.2.1 → r.2.2 = q) :
    padAt { al with pads := rs.reverse ++ al.pads } x = q := by
  have hk' : padKnown { al with pads := rs.reverse ++ al.pads } = true := by simpa [padKnown] using hk
  simp only [padAt, hk', Bool.not_true, Bool.false_eq_true, ite_false]
  rw [List.find?_append]
  obtain ⟨r, hr, h1, h2⟩ := hc
  cases hf : (rs.reverse).find? (fun (lo, hi, _) => decide (lo ≤ x) && decide (x < hi)) with
  | none =>
    have := List.find?_eq_none.mp hf r (List.mem_reverse.mpr hr)
    simp [h1, h2] at this
  | some r' =>
    have hm := List.mem_of_find?_eq_some hf
    have hp := List.find?_some hf
    obtain ⟨a1, a2, a3⟩ := r'
    simp only [Bool.and_eq_true, decide_eq_true_eq] at hp
    simp only [Option.some_or]
    exact hq _ (List.mem_reverse.mp hm) hp.1 hp.2

/-- And a byte no range covers (outside the unions) keeps its state. -/
theorem padAt_setPadsAll_out (al : Alloc) (rs : List (Nat × Nat × Repr.Pad)) (x : Nat)
    (hn : ∀ r ∈ rs, ¬ (r.1 ≤ x ∧ x < r.2.1)) : padAt { al with pads := rs.reverse ++ al.pads } x = padAt al x := by
  have hkk : padKnown { al with pads := rs.reverse ++ al.pads } = padKnown al := by simp [padKnown]
  simp only [padAt, hkk]
  split
  · rfl
  · rw [List.find?_append]
    have : (rs.reverse).find? (fun (lo, hi, _) => decide (lo ≤ x) && decide (x < hi)) = none := by
      apply List.find?_eq_none.mpr
      intro r hr
      have := hn r (List.mem_reverse.mp hr)
      obtain ⟨a1, a2, a3⟩ := r
      simp only [Bool.and_eq_true, decide_eq_true_eq]
      exact this
    simp [this]

/-- So, for a copy: at each byte `lo + y` of a union of the destination (at `lo`) that a range covers, the destination's padding state
after the copy is the source's at `slo + y`. -/
theorem copy_union_byte (t : Target) (L : Layouts) (a al : Alloc) (ty : Ty) (slo lo y : Nat) (rs : List (Nat × Nat × Repr.Pad))
    (h : unionPads t L a ty slo = some rs) (hk : padKnown al = true)
    (hc : ∃ r ∈ shiftPads lo rs, r.1 ≤ lo + y ∧ lo + y < r.2.1) :
    padAt { al with pads := (shiftPads lo rs).reverse ++ al.pads } (lo + y) = padAt a (slo + y) :=
  padAt_setPadsAll_in al _ _ _ hk hc fun r hr h1 h2 => shiftPads_source t L a ty slo lo rs h r hr y h1 h2

end Cxx.Eval
