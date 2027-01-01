import Cxx.Eval.Const
import Formal.CreatedPad
import Formal.FoldPad
/-! A union's padding after its active member changes and after its aggregate initialization (S87; [class.union.general]/5,
[obj.lifetime]/5, [dcl.init.aggr]/6, [basic.indet]/1; MODEL.md 9.1's S87 [D] and 9.4's S87 [I]). The cheap properties:

- `S85.trickPad`, `S85.unionFree`, `trickPad_unionFree` (with S83's `trickPad_zero_fuel`, `trickPad_scalar`, moved here): S85's `trickPad` (copied), which S87 removes, changed no state on a type
  without unions (its only effect was its union case, `padMaybeZero`), so removing it changes nothing there.
- `switchPads_init`, `switchPads_not_switched`, `endPads_fold`, `setPadsAll_nil`: in an initialization (`setActive`'s `init`), where
  no member was active, and in a folded form (`endActive`'s `fold`) the union steps write no padding range, so `Alloc.pad` and
  `Alloc.pads` are unchanged; `endPads_not_fold`: an explicit end of the active member's lifetime makes the union's bytes not known.
- `createdPads_byte`: a padding byte of the new member over a byte of the old member's value representation gets that byte
  (`Pad.ofByte v`: `Pad.byte v`, or `zero` for 0).
- `coalescePads_within`, `createdPads_within`, `memberPads_within`, `switchPads_outside`: the ranges lie within the old member's
  bytes and the new member's, so a byte of the union outside both keeps its state. -/
namespace Cxx.Eval

namespace S85
/-- S85's `trickPad` (`Machine.lean` before S87). -/
def trickPad (i : Nat) (root : Ty) (base : List Nat) : Nat → List Nat → Ty → M Unit
  | 0, _, _ => pure ()
  | f + 1, q, ty => do
    let t := (← get).target
    let L := (← get).layouts
    match ty with
    | .array _ et n =>
      if et.hasClass then
        for k in List.range n do trickPad i root base f (q ++ [k]) et
    | .classT id =>
      match L.cls? id with
      | none => pure ()
      | some c =>
        let (lo, hi) := subRange t L root (base ++ q)
        if c.isUnion then padMaybeZero i lo hi
        else if c.aggregate then
          for (kq, kt, _, _) in classKids c false (base ++ q) 0 do
            trickPad i root base f (kq.drop base.length) kt
    | _ => pure ()

/-- A type none of whose subobjects `trickPad` walks is of a union type, within `f` levels. -/
def unionFree (L : Layouts) : Nat → Ty → Bool
  | 0, _ => true
  | f + 1, .array _ et _ => unionFree L f et
  | f + 1, .classT id => match L.cls? id with
    | none => true
    | some c => !c.isUnion && (c.members.all fun mt => unionFree L f mt) && (c.vbases.all fun v => unionFree L f (.classT v))
  | _ + 1, _ => true
end S85

/-- S83's lemmas on `trickPad` (from `Formal/PadZero.lean`), for S85's copy. -/
theorem trickPad_zero_fuel (i : Nat) (root : Ty) (base q : List Nat) (ty : Ty) (s : State) :
    (S85.trickPad i root base 0 q ty).run s = .ok () s := by
  simp [S85.trickPad, pure, EStateM.pure, EStateM.run]

theorem trickPad_scalar (i : Nat) (root : Ty) (base q : List Nat) (b : Basic) (f : Nat) (s : State) :
    (S85.trickPad i root base (f + 1) q (.basic b)).run s = .ok () s := by
  simp [S85.trickPad, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure, EStateM.pure, EStateM.run]

theorem classKids_ty (c : ClassLayout) (p : List Nat) (o : Nat) :
    ∀ x ∈ classKids c false p o, x.2.1 ∈ c.members ∨ ∃ v ∈ c.vbases, x.2.1 = .classT v := by
  intro x hx
  unfold classKids at hx
  simp only [List.mem_append, List.mem_filterMap] at hx
  rcases hx with ⟨⟨mt, k⟩, hm, he⟩ | hx
  · have hmt : mt ∈ c.members := (List.mem_zipIdx hm).2.2 ▸ List.getElem_mem _
    split at he
    · cases he
    · split at he
      · cases he; exact Or.inl hmt
      · split at he <;> (cases he; exact Or.inl hmt)
  · simp only [Bool.false_eq_true, ↓reduceIte, List.mem_map] at hx
    obtain ⟨⟨v, j⟩, hv, he⟩ := hx
    subst he
    exact Or.inr ⟨v, (List.mem_zipIdx hv).2.2 ▸ List.getElem_mem _, rfl⟩

theorem forIn_noop {α : Type} (l : List α) (b : α → PUnit → M (ForInStep PUnit)) (s : State)
    (h : ∀ x ∈ l, b x PUnit.unit s = .ok (.yield PUnit.unit) s) : (forIn l PUnit.unit b) s = .ok PUnit.unit s := by
  induction l with
  | nil => rfl
  | cons x xs ih =>
    simp only [List.forIn_cons]
    have hx := h x (List.mem_cons_self ..)
    have ih' := ih (fun y hy => h y (List.mem_cons_of_mem _ hy))
    show EStateM.bind (b x PUnit.unit) _ s = _
    simp only [EStateM.bind, hx]
    exact ih'

theorem trickPad_unionFree (i : Nat) (root : Ty) (base : List Nat) :
    ∀ f q ty (s : State), S85.unionFree s.layouts f ty = true → (S85.trickPad i root base f q ty).run s = .ok () s := by
  intro f
  induction f with
  | zero => intro q ty s _; rfl
  | succ f ih =>
    intro q ty s h
    cases ty with
    | array cq et n =>
      simp only [S85.unionFree] at h
      simp only [S85.trickPad, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, EStateM.run]
      split
      · unfold EStateM.bind
        erw [forIn_noop]
        · rfl
        · intro k _
          have := ih (q ++ [k]) et s h
          simp only [EStateM.run] at this
          simp only [this, pure, EStateM.pure]
      · rfl
    | classT id =>
      simp only [S85.unionFree] at h
      simp only [S85.trickPad, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, EStateM.run]
      cases hc : s.layouts.cls? id with
      | none => rfl
      | some c =>
        simp only [hc, Bool.and_eq_true, Bool.not_eq_true', List.all_eq_true] at h
        obtain ⟨⟨hu, hm⟩, hv⟩ := h
        simp only [hu, Bool.false_eq_true, ↓reduceIte]
        split
        · unfold EStateM.bind
          erw [forIn_noop]
          · rfl
          · intro x hx
            obtain ⟨kq, kt, ko, kp⟩ := x
            have hk : S85.unionFree s.layouts f kt = true := by
              rcases classKids_ty c _ _ _ hx with h1 | ⟨v, h2, h3⟩
              · exact hm kt h1
              · simp only at h3; subst h3; exact hv v h2
            have := ih (kq.drop base.length) kt s hk
            simp only [EStateM.run] at this
            simp only [this, pure, EStateM.pure]
        · rfl
    | _ => simp [S85.trickPad, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, pure, EStateM.pure, EStateM.run]

theorem switchPads_init (t : Target) (L : Layouts) (a : Alloc) (pre : List Nat) (k old : Nat) (sw : Bool) :
    switchPads t L a pre k old sw true = [] := by
  simp [switchPads]

theorem switchPads_not_switched (t : Target) (L : Layouts) (a : Alloc) (pre : List Nat) (k old : Nat) (init : Bool) :
    switchPads t L a pre k old false init = [] := by
  simp [switchPads]

theorem endPads_fold (t : Target) (L : Layouts) (a : Alloc) (pre : List Nat) : endPads t L a pre true = [] := rfl

theorem endPads_not_fold (t : Target) (L : Layouts) (a : Alloc) (pre : List Nat) :
    endPads t L a pre false = [((subRange t L a.ty pre).1, (subRange t L a.ty pre).2, .opaque)] := rfl

/-- No range, no change of the state (so of `Alloc.pad` and `Alloc.pads`). -/
theorem setPadsAll_nil (i : Nat) (s : State) : (setPadsAll i []).run s = .ok () s := rfl

/-- The bytes of a range `coalescePads` gives are bytes of the list. -/
theorem coalescePads_within (per : List (Nat × Repr.Pad)) :
    ∀ r ∈ coalescePads per, ∀ y, r.1 ≤ y → y < r.2.1 → ∃ p, (y, p) ∈ per := by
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
      exact ⟨p0, by rw [show y = x0 by omega]; simp⟩
    | cons q more =>
      obtain ⟨lo, hi, q0⟩ := q
      rw [hc] at hr
      simp only at hr
      split at hr
      · rename_i hj
        simp only [Bool.and_eq_true, beq_iff_eq] at hj
        simp only [List.mem_cons] at hr
        rcases hr with hr | hr
        · subst hr
          simp only at h1 h2
          by_cases hy : y = x0
          · exact ⟨p0, by subst hy; simp⟩
          · obtain ⟨p, hp⟩ := ih (lo, hi, q0) (by rw [hc]; simp) y (by simp only; omega) (by simpa using h2)
            exact ⟨p, List.mem_cons_of_mem _ hp⟩
        · obtain ⟨p, hp⟩ := ih r (by rw [hc]; exact List.mem_cons_of_mem _ hr) y h1 h2
          exact ⟨p, List.mem_cons_of_mem _ hp⟩
      · simp only [List.mem_cons] at hr
        rcases hr with hr | hr | hr
        · subst hr
          simp only at h1 h2
          exact ⟨p0, by rw [show y = x0 by omega]; simp⟩
        · subst hr
          obtain ⟨p, hp⟩ := ih (lo, hi, q0) (by rw [hc]; simp) y h1 h2
          exact ⟨p, List.mem_cons_of_mem _ hp⟩
        · obtain ⟨p, hp⟩ := ih r (by rw [hc]; exact List.mem_cons_of_mem _ hr) y h1 h2
          exact ⟨p, List.mem_cons_of_mem _ hp⟩

/-- The ranges `createdPads` gives for one object lie within its bytes, by the offsets from `off0`. -/
theorem createdPads_within (t : Target) (L : Layouts) (T : Ty) (bitAt : Nat → Repr.Bit) (s off0 : Nat) :
    ∀ r ∈ createdPads t L T bitAt s off0 1, ∀ y, r.1 ≤ y → y < r.2.1 → off0 ≤ y ∧ y < off0 + Repr.size t L T := by
  intro r hr y h1 h2
  unfold createdPads at hr
  obtain ⟨p, hp⟩ := coalescePads_within _ r hr y h1 h2
  simp only [List.mem_flatMap, List.mem_range, List.mem_filterMap] at hp
  obtain ⟨k, hk, ⟨m, b⟩, hm, he⟩ := hp
  have hk0 : k = 0 := by omega
  subst hk0
  have hb : b < Repr.size t L T := by
    have := (List.mem_zipIdx hm).2.1
    simpa using this
  split at he
  · simp only [Option.map_eq_some_iff, Prod.mk.injEq] at he
    obtain ⟨_, _, h3, _⟩ := he
    omega
  · cases he

/-- The ranges `memberPads` gives lie within the new member's bytes. -/
theorem memberPads_within (t : Target) (L : Layouts) (a : Alloc) (pre : List Nat) (k : Nat) :
    ∀ r ∈ memberPads t L a pre k, ∀ y, r.1 ≤ y → y < r.2.1 →
      (subRange t L a.ty pre).1 ≤ y ∧ y < (subRange t L a.ty pre).1 + Repr.size t L (L.typeAt a.ty (pre ++ [k])) := by
  intro r hr y h1 h2
  unfold memberPads at hr
  simp only at hr
  split at hr
  · cases hr
  · exact createdPads_within _ _ _ _ _ _ r hr y h1 h2

/-- So a byte of the union outside both the old member's bytes and the new member's is in no range `setActive` writes: it keeps
its padding state. -/
theorem switchPads_outside (t : Target) (L : Layouts) (a : Alloc) (pre : List Nat) (k old : Nat) (sw init : Bool) (y : Nat)
    (hold : ¬ ((subRange t L a.ty (pre ++ [old])).1 ≤ y ∧ y < (subRange t L a.ty (pre ++ [old])).2))
    (hnew : ¬ ((subRange t L a.ty pre).1 ≤ y ∧ y < (subRange t L a.ty pre).1 + Repr.size t L (L.typeAt a.ty (pre ++ [k])))) :
    ∀ r ∈ switchPads t L a pre k old sw init, ¬ (r.1 ≤ y ∧ y < r.2.1) := by
  intro r hr hy
  unfold switchPads at hr
  split at hr
  · simp only [List.mem_cons] at hr
    rcases hr with hr | hr
    · subst hr; exact hold hy
    · exact hnew (memberPads_within t L a pre k r hr y hy.1 hy.2)
  · cases hr

/-- The new member's padding byte over a byte of the old member's value representation: for a member of one byte none of whose bits
is a value bit (an empty class), over a byte whose value is `v`, the one range `createdPads` gives has `Pad.ofByte v` (`Pad.byte v`,
`zero` for 0, `Formal/CreatedPad.lean`'s `ofByte_ne_zero`, `ofByte_zero`). -/
theorem createdPads_byte (t : Target) (L : Layouts) (T : Ty) (bitAt : Nat → Repr.Bit) (s off0 v : Nat) (hv : v < 256)
    (hsz : Repr.size t L T = 1) (hvb : valueBits t L T = [])
    (hb : ∀ j, j < 8 → bitAt (8 * s + j) = (Repr.Byte.val v).bitAt j) :
    createdPads t L T bitAt s off0 1 = [(off0, off0 + 1, Repr.Pad.ofByte v)] := by
  have hp := padOfBits_val v hv
  have hl : ((List.range 8).map fun j => some (bitAt (8 * s + j))) =
      (List.range 8).map fun j => some ((Repr.Byte.val v).bitAt j) := by
    apply List.map_congr_left
    intro j hj
    rw [hb j (List.mem_range.mp hj)]
  rw [← hl] at hp
  unfold createdPads
  simp only [hsz, hvb, List.any_nil, Bool.not_false]
  simp only [List.range_succ, List.range_zero, List.nil_append, List.map_cons, List.map_nil, List.zipIdx_cons,
    List.zipIdx_nil, List.filterMap_cons, List.filterMap_nil, List.flatMap_cons, List.flatMap_nil, List.any_cons, id,
    Bool.true_or, ↓reduceIte, Nat.zero_add, Nat.add_zero, Nat.zero_mul, List.append_nil, List.cons_append] at hp ⊢
  simp only [Nat.reduceAdd] at hp ⊢
  rw [hp]
  simp [coalescePads]

end Cxx.Eval
