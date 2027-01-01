import Cxx.Eval.Machine
import Formal.ObjRepr
/-! The bytes of bit-fields and padding (S81; [basic.types.general]/2, [class.bit]/1, [basic.indet]/1, [bit.cast]/2,
[obj.lifetime]/5; MODEL.md 9.1's S81 [D]s and [I]s, 10). The cheap properties of the pure module (`Repr.lean`):

- `bitsNat_lowBits`, `lowBits_length`, `fieldBits_length`: a bit-field's `w` bits represent its value modulo 2^w.
- `decodeField_fieldBits_unsigned`, `decodeField_fieldBits_signed`, `decodeField_fieldBits_bool`: the bits `fieldBits` gives a
  bit-field decode (`decodeField`) to the value `bitValue` stored, so a bit-field created over a bit-field's bits has its value.
- `bitsState_indet`, `ofBits_indet`: a byte (or a value representation) with an indeterminate bit is indeterminate, by
  [basic.indet]/1's rule, whatever its other bits.
- `ofBits_err`: one with an erroneous bit and no indeterminate or unknown bit is erroneous.
- `pad_zero_bit`: the padding state of static storage and of zero-initialization gives zero bits.
- `regionBytesP_old`: without bit-fields and with every padding state unknown, the bytes are S80's (`regionBytes`).
- `leafBit_field_iff`: a bit-field leaf holds exactly its `w` bits from bit `sh` of its first byte (S82: its value bits).

And of the machine's use (`Machine.lean`, S81 steps 3 to 5):

- `padAt_obtained`, `padAt_static`, `padAt_latest`, `padAt_unknown`: the padding state is the storage's when obtained (zero for static
  storage duration) until a range changes it, the latest range winning (a zero-initialization's zero), and not known where an object of
  the allocation ended its lifetime.
- `zeroInitMarked_valueInit` (S83: restated for `Elab.markZero`), `itemPaths_marks`: a value-initialization's list is marked, and the steps of construction and full-expression
  marks are no items for `trickPad` (S81's; S87 removed it).
- `leafOf_plain`, `bitFieldOf_isSome`: a leaf that is no bit-field is S80's, and `bitFieldOf` agrees with `isBitFieldAt`, so without
  bit-fields `byteAt`'s bytes are S80's (with `regionBytesP_old` where the padding state is not known).
- `cellOfDecoded_val`, `cellOfDecoded_indet`, `cellOfDecoded_opaque`, `createdObjCells_part`: a class created over bytes gives each scalar
  subobject (no bit-field, its cell written once) the cell of `decode` of its bytes.
-/
namespace Cxx.Repr

theorem lowBits_length (w n : Nat) : (lowBits w n).length = w := by
  induction w generalizing n with
  | zero => rfl
  | succ w ih => simp [lowBits, ih]

theorem fieldBits_length (w : Nat) (s : Scalar) : (fieldBits w s).length = w := by
  cases s <;> simp [fieldBits, lowBits_length]

theorem bitsNat_lowBits (w n : Nat) : bitsNat (lowBits w n) = n % 2 ^ w := by
  induction w generalizing n with
  | zero => simp [lowBits, bitsNat]; omega
  | succ w ih =>
    simp only [lowBits, bitsNat, ih]
    have : (if (Bit.val (n % 2 == 1) == Bit.val true) = true then 1 else 0) = n % 2 := by
      by_cases h : n % 2 = 1 <;> simp [h] <;> omega
    rw [this, Nat.pow_succ, Nat.mul_comm (2 ^ w) 2, Nat.mod_mul]

theorem lowBits_vals (w n : Nat) : ∀ b ∈ lowBits w n, ∃ v, b = .val v := by
  induction w generalizing n with
  | zero => simp [lowBits]
  | succ w ih =>
    intro b hb
    simp only [lowBits, List.mem_cons] at hb
    rcases hb with h | h
    · exact ⟨_, h⟩
    · exact ih _ b h

theorem bitsState_vals (bs : List Bit) (h : ∀ b ∈ bs, ∃ v, b = .val v) : bitsState bs = .val (bitsNat bs) := by
  have hi : bs.any (· == .indet) = false := by
    rw [List.any_eq_false]; intro b hb; obtain ⟨v, rfl⟩ := h b hb; simp
  have ho : bs.any (· == .opaque) = false := by
    rw [List.any_eq_false]; intro b hb; obtain ⟨v, rfl⟩ := h b hb; simp
  have he : bs.any (· == .err) = false := by
    rw [List.any_eq_false]; intro b hb; obtain ⟨v, rfl⟩ := h b hb; simp
  simp [bitsState, hi, ho, he]

theorem bitsState_fieldBits (w : Nat) (v : Int) :
    bitsState (fieldBits w (.int v)) = .val ((v.emod (2 ^ w)).toNat % 2 ^ w : Nat) := by
  rw [fieldBits, bitsState_vals _ (lowBits_vals _ _), bitsNat_lowBits]

theorem emod_toNat_lt (v : Int) (w : Nat) : (v.emod (2 ^ w)).toNat < 2 ^ w := by
  have hp : (0 : Int) < ((2 ^ w : Nat) : Int) := by have := Nat.two_pow_pos w; omega
  have h2 := Int.emod_lt_of_pos v hp
  have h1 := Int.emod_nonneg v (b := ((2 ^ w : Nat) : Int)) (by omega)
  have hc : (2 : Int) ^ w = ((2 ^ w : Nat) : Int) := by simp
  have he : v.emod ((2 ^ w : Nat) : Int) = v % ((2 ^ w : Nat) : Int) := rfl
  rw [hc, he]; omega

/-- The bits of an unsigned bit-field's value below 2^w decode to it. -/
theorem decodeField_fieldBits_unsigned (t : Target) (L : Layouts) (ty : Ty) (b : Basic) (w : Nat) (v : Nat)
    (hb : reprBasic L ty = some b) (hbool : b ≠ .bool) (hs : b.isSigned t = false) (hw : 0 < w) (hv : v < 2 ^ w) :
    decodeField t L ty w (fieldBits w (.int v)) = .val v := by
  have hc : (2 : Int) ^ w = ((2 ^ w : Nat) : Int) := by simp
  have hm : ((v : Int).emod (2 ^ w)).toNat = v := by
    have : (v : Int).emod (2 ^ w) = v := by rw [hc]; exact Int.emod_eq_of_lt (by omega) (by omega)
    rw [this]; simp
  have hw0 : (w == 0) = false := by simp; omega
  have hbb : (b == .bool) = false := by cases b <;> first | rfl | exact absurd rfl hbool
  simp only [decodeField, hb, fieldBits_length, bne_self_eq_false, Bool.false_or, hw0, bitsState_fieldBits, hm,
    Nat.mod_eq_of_lt hv, hbb, hs, Bool.false_and, Bool.false_eq_true, ↓reduceIte]

/-- The bits of a signed bit-field's value in the range of width `w` decode to it. -/
theorem decodeField_fieldBits_signed (t : Target) (L : Layouts) (ty : Ty) (b : Basic) (w : Nat) (v : Int)
    (hb : reprBasic L ty = some b) (hbool : b ≠ .bool) (hs : b.isSigned t = true) (hw : 0 < w)
    (hlo : -(((2 ^ (w - 1) : Nat) : Int)) ≤ v) (hhi : v < ((2 ^ (w - 1) : Nat) : Int)) :
    decodeField t L ty w (fieldBits w (.int v)) = .val v := by
  have hw0 : (w == 0) = false := by simp; omega
  have hbb : (b == .bool) = false := by cases b <;> first | rfl | exact absurd rfl hbool
  simp only [decodeField, hb, fieldBits_length, bne_self_eq_false, Bool.false_or, hw0, bitsState_fieldBits]
  rw [Nat.mod_eq_of_lt (emod_toNat_lt v w)]
  generalize hM : 2 ^ (w - 1) = M at *
  have hMpos : 0 < M := by rw [← hM]; exact Nat.two_pow_pos _
  have hm : (2 : Nat) ^ w = 2 * M := by rw [← hM, ← Nat.pow_succ']; congr 1; omega
  have key : (2 : Int) ^ w = ((2 * M : Nat) : Int) := by rw [← hm]; simp
  have key2 : (2 : Int) ^ (w - 1) = ((M : Nat) : Int) := by rw [← hM]; simp
  simp only [hbb, hs, Bool.false_eq_true, ↓reduceIte, Bool.true_and, key, key2]
  by_cases hv : 0 ≤ v
  · have he : v.emod (((2 * M : Nat)) : Int) = v := Int.emod_eq_of_lt hv (by push_cast; omega)
    rw [he]
    have : ¬ ((v.toNat : Nat) : Int) ≥ ((M : Nat) : Int) := by omega
    simp only [this, decide_false, Bool.false_eq_true, ↓reduceIte]; congr 1; omega
  · have he := emod_neg_add v ((2 * M : Nat) : Int) (by push_cast; omega) (by push_cast; omega) (by omega)
    have he' : v.emod (((2 * M : Nat)) : Int) = v + ((2 * M : Nat) : Int) := he
    rw [he']
    have : ((v + ((2 * M : Nat) : Int)).toNat : Int) ≥ ((M : Nat) : Int) := by push_cast; omega
    simp only [this, decide_true, ↓reduceIte]; congr 1; push_cast; omega

/-- A `bool` bit-field's bit decodes to its value. -/
theorem decodeField_fieldBits_bool (t : Target) (L : Layouts) (ty : Ty) (v : Nat)
    (hb : reprBasic L ty = some .bool) (hv : v ≤ 1) :
    decodeField t L ty 1 (fieldBits 1 (.int v)) = .val v := by
  have hm : ((v : Int).emod (2 ^ 1)).toNat = v := by
    have : (v : Int).emod (2 ^ 1) = v := Int.emod_eq_of_lt (by omega) (by simp; omega)
    rw [this]; simp
  simp only [decodeField, hb, fieldBits_length, bitsState_fieldBits, hm]
  rw [Nat.mod_eq_of_lt (by omega)]
  have : ((v : Nat) : Int) ≤ 1 := by omega
  have hbt : (Basic.bool == Basic.bool) = true := rfl
  simp only [hbt, ↓reduceIte, this]
  rfl

/-- [basic.indet]/1: a value representation with an indeterminate bit is indeterminate, whatever its other bits ... -/
theorem bitsState_indet (bs : List Bit) (h : Bit.indet ∈ bs) : bitsState bs = .indet := by
  have : bs.any (· == .indet) = true := List.any_eq_true.mpr ⟨_, h, by decide⟩
  simp [bitsState, this]

theorem ofBits_indet (bs : List Bit) (h : Bit.indet ∈ bs) : ofBits bs = .indet := by
  simp [ofBits, bitsState_indet bs h]

/-- ... and one with an erroneous bit, and none indeterminate or unknown, erroneous. -/
theorem ofBits_err (bs : List Bit) (h : Bit.err ∈ bs) (hi : Bit.indet ∉ bs) (ho : Bit.opaque ∉ bs) : ofBits bs = .err := by
  have h1 : bs.any (· == .indet) = false := by
    rw [List.any_eq_false]; intro b hb hb'; exact hi (by simp at hb'; exact hb' ▸ hb)
  have h2 : bs.any (· == .opaque) = false := by
    rw [List.any_eq_false]; intro b hb hb'; exact ho (by simp at hb'; exact hb' ▸ hb)
  have h3 : bs.any (· == .err) = true := List.any_eq_true.mpr ⟨_, h, by decide⟩
  simp [ofBits, bitsState, h1, h2, h3]

/-- The padding state of static storage duration and of zero-initialization gives zero bits ([basic.start.static]/2,
[dcl.init.general]/5). -/
theorem pad_zero_bit (j : Nat) : Pad.zero.bit j = .val false := rfl

theorem ofBits_opaque8 : ofBits ((List.range 8).map fun _ => Bit.opaque) = .opaque := by decide

theorem findSome_leafBit_none (t : Target) (L : Layouts) (leaves : List Leaf) (x j : Nat) (hj : j < 8)
    (hf : ∀ lf ∈ leaves, lf.field = none)
    (hn : ∀ lf ∈ leaves, ¬ (lf.off ≤ x ∧ x < lf.off + size t L lf.ty)) :
    leaves.findSome? (leafBit t L · (8 * x + j)) = none := by
  rw [List.findSome?_eq_none_iff]
  intro lf hlf
  have h1 := hf lf hlf
  have h2 := hn lf hlf
  simp only [leafBit, h1]
  split
  · rename_i h
    simp at h
    exact absurd ⟨by omega, by omega⟩ h2
  · rfl

theorem find_field_none (t : Target) (L : Layouts) (leaves : List Leaf) (x : Nat) (hf : ∀ lf ∈ leaves, lf.field = none) :
    leaves.find? (fun lf => lf.field.isNone && lf.off ≤ x && x < lf.off + size t L lf.ty) =
      leaves.find? (fun lf => lf.off ≤ x && x < lf.off + size t L lf.ty) := by
  induction leaves with
  | nil => rfl
  | cons a as ih =>
    have ha := hf a (by simp)
    simp only [List.find?_cons, ha, Option.isNone_none, Bool.true_and]
    rw [ih (fun lf h => hf lf (by simp [h]))]

/-- Without bit-fields, and with every padding state not known, `regionBytesP` is S80's `regionBytes`. -/
theorem regionBytesP_old (t : Target) (L : Layouts) (leaves : List Leaf) (s e : Nat)
    (hf : ∀ lf ∈ leaves, lf.field = none) :
    regionBytesP t L leaves (fun _ => .opaque) s e = regionBytes t L leaves s e := by
  unfold regionBytesP regionBytes
  apply List.map_congr_left
  intro k _
  simp only
  rw [find_field_none t L leaves (s + k) hf]
  split
  · rfl
  · rename_i hnone
    rw [List.find?_eq_none] at hnone
    have hn : ∀ lf ∈ leaves, ¬ (lf.off ≤ s + k ∧ s + k < lf.off + size t L lf.ty) := by
      intro lf hlf h; have := hnone lf hlf; simp_all
    have : ((List.range 8).map fun j => ((leaves.findSome? (leafBit t L · (8 * (s + k) + j))).getD ((Pad.opaque).bit j))) =
        (List.range 8).map fun _ => Bit.opaque := by
      apply List.map_congr_left
      intro j hj
      rw [findSome_leafBit_none t L leaves (s + k) j (by simpa using hj) hf hn]
      rfl
    rw [this]; exact ofBits_opaque8

end Cxx.Repr

namespace Cxx.Repr

/-- A bit-field leaf holds exactly the `w` bits from bit `sh` of the byte at its offset (the bits `bitValue`'s store writes,
counted by `Layouts.fieldStep` from the least significant bit); S82: its value bits, `Layouts.valueWidth`'s `w` of them, the extra
bits of one wider than its type padding bits. -/
theorem leafBit_field_iff (t : Target) (L : Layouts) (lf : Leaf) (sh w i : Nat) (hf : lf.field = some (sh, w)) :
    (leafBit t L lf i).isSome = (8 * lf.off + sh ≤ i && i < 8 * lf.off + sh + L.valueWidth t lf.ty w) := by
  simp only [leafBit, hf]
  split <;> simp_all

end Cxx.Repr

namespace Cxx.Eval

/-- The padding state of storage obtained (no later range): its state then, where the machine knows it. -/
theorem padAt_obtained (a : Alloc) (x : Nat) (hk : padKnown a = true) (hp : a.pads = []) : padAt a x = a.pad := by
  simp [padAt, hk, hp]

/-- A static allocation's padding bytes are zero until a later range changes them ([basic.start.static]/2). -/
theorem padAt_static (a : Alloc) (x : Nat) (hk : padKnown a = true) (hp : a.pads = []) (hz : a.pad = .zero) :
    padAt a x = .zero := by
  rw [padAt_obtained a x hk hp, hz]

/-- The latest range holding a byte gives its padding state: a zero-initialization's zero ([dcl.init.general]/5). -/
theorem padAt_latest (a : Alloc) (lo hi x : Nat) (p : Repr.Pad) (hk : padKnown a = true) (h1 : lo ≤ x) (h2 : x < hi) :
    padAt { a with pads := (lo, hi, p) :: a.pads } x = p := by
  have hk' : padKnown { a with pads := (lo, hi, p) :: a.pads } = true := by simpa [padKnown] using hk
  simp [padAt, hk', h1, h2]

/-- Where the machine does not know the storage (an object in it ended its lifetime), every padding state is opaque. -/
theorem padAt_unknown (a : Alloc) (x : Nat) (hk : padKnown a = false) : padAt a x = .opaque := by
  simp [padAt, hk]

/-- A value-initialization's list, as semantic analysis writes it, is marked (S83: `Elab.markZero`, `TExpr.padding .zero`; before,
the first step `([], .zero ty)` itself, `zeroInitMarked`), and so the machine zeroes the padding of the object it initializes
(`Formal/PadZero.lean`'s `padMark_zero`). -/
theorem zeroInitMarked_valueInit (c : Lookup.ClassId) (inits : List (List Nat × TExpr)) :
    Elab.markZero [] (.classT c) (([], .zero (.classT c)) :: inits) =
      ([], .padding .zero) :: ([], .zero (.classT c)) :: inits := by
  simp [Elab.markZero, Ty.hasClass]

/-- The steps of construction and the marks of full-expressions are no items for `trickPad` (S81's; S87 removed it). -/
theorem itemPaths_marks (p : List Nat) (rest : List (List Nat × TExpr)) :
    itemPaths ((p, .fullStart) :: rest) = itemPaths rest ∧ itemPaths ((p, .fullEnd) :: rest) = itemPaths rest ∧
      itemPaths ((p, .endActive) :: rest) = itemPaths rest := by
  simp [itemPaths]

/-- A non-bit-field object's leaf is S80's (no `field`), so without bit-fields the bytes are S80's (`Repr.regionBytesP_old`). -/
theorem leafOf_plain (L : Layouts) (al : Alloc) (o : RegionObj) (h : bitFieldOf L al.ty o.path = none) :
    regionLeaves.leafOf L al o =
      { off := o.off, ty := o.ty, val := (cellScalar al (L.cellIndex al.ty o.path)).1,
        plain := (match o.ty with | .ref .. => false | _ => true) } := by
  unfold regionLeaves.leafOf; rw [h]; rfl

/-- `bitFieldOf` is `isBitFieldAt` with the bits: one is some exactly where the other is true. -/
theorem bitFieldOf_isSome (L : Layouts) (root : Ty) (path : List Nat) :
    (bitFieldOf L root path).isSome = isBitFieldAt L root path := by
  unfold bitFieldOf isBitFieldAt
  split
  · rfl
  · split
    · rename_i id _
      cases h : L.cls? id <;> simp [h]
    · rfl

/-- The cell of a scalar with a decoded value holds it, unmarked (as S80's `createdCells`). -/
theorem cellOfDecoded_val (v : Int) : cellOfDecoded (.val v) = (some (.int v), false, false) := rfl
theorem cellOfDecoded_indet : cellOfDecoded .indet = (none, true, false) := rfl
theorem cellOfDecoded_opaque : cellOfDecoded .opaque = (none, true, true) := rfl

theorem foldl_set_other {α β : Type} (f : β → Nat) (g : β → α) (xs : List β) (acc : Array α) (j : Nat)
    (h : ∀ x ∈ xs, f x ≠ j) : (xs.foldl (fun a x => a.set! (f x) (g x)) acc)[j]? = acc[j]? := by
  induction xs generalizing acc with
  | nil => rfl
  | cons y ys ih =>
    simp only [List.foldl_cons]
    rw [ih _ (fun x hx => h x (by simp [hx]))]
    have := h y (by simp)
    simp [Array.set!, Array.getElem?_setIfInBounds, this]

theorem foldl_set_size {α β : Type} (f : β → Nat) (g : β → α) (xs : List β) (acc : Array α) :
    (xs.foldl (fun a x => a.set! (f x) (g x)) acc).size = acc.size := by
  induction xs generalizing acc with
  | nil => rfl
  | cons y ys ih => simp only [List.foldl_cons]; rw [ih]; simp [Array.set!]

theorem foldl_setIf_size {α β : Type} (f : β → Nat) (g : β → α) (xs : List β) (acc : Array α) :
    (xs.foldl (fun a x => a.setIfInBounds (f x) (g x)) acc).size = acc.size := by
  induction xs generalizing acc with
  | nil => rfl
  | cons y ys ih => simp only [List.foldl_cons]; rw [ih]; simp

/-- `createdObjCells` of one object of a class type gives the cell of each scalar subobject that is no bit-field and whose cell no
later part writes the `decode` of its bytes in the region ([obj.lifetime]/5's values, reading (a), MODEL.md 9.4's S81 [I]). -/
theorem createdObjCells_part (t : Target) (L : Layouts) (T : Ty) (leaves : List Repr.Leaf) (pad : Nat → Repr.Pad) (s : Nat)
    (ps qs : List (List Nat × Ty × Nat × Option (Nat × Nat))) (q : List Nat) (ty : Ty) (off : Nat)
    (hparts : scalarParts t L 1000 [] T 0 = ps ++ (q, ty, off, none) :: qs)
    (hq : ∀ x ∈ qs, L.cellIndex T x.1 ≠ L.cellIndex T q) (hlt : L.cellIndex T q < L.cellCount T) :
    (createdObjCells t L T leaves pad s 1)[L.cellIndex T q]? =
      some (cellOfDecoded (Repr.decode t L ty
        (Repr.regionBytesP t L leaves pad (s + off) (s + off + Repr.size t L ty)))) := by
  simp only [createdObjCells, List.range_one, List.flatMap_cons, List.flatMap_nil, List.append_nil, Nat.zero_mul,
    Nat.add_zero, hparts, List.foldl_append, List.foldl_cons, Array.getElem?_toList]
  rw [foldl_set_other _ _ qs _ _ hq]
  simp [Array.set!, Array.getElem?_setIfInBounds, createdObjCells.partDecoded, foldl_setIf_size, hlt]

end Cxx.Eval
