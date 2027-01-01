import Cxx.Eval.Machine
import Formal.PadBits
import Formal.BitConst
/-! Bit-fields wider than their type (S82; [class.bit]/1, /4, [basic.types.general]/2, [conv.prom]/5, [expr.assign]/4; the Itanium C++
ABI 2.4 II's case `sizeof(T)*8 < n`; MODEL.md 9.1's, 10's and 14's S82 entries). The cheap properties:

- `fieldStep_narrow`, `shiftStep_narrow`, `bitsStep_same`, `foldl_fieldStep_narrow`, `foldl_shiftStep_narrow`: with every width at
  most its type's size in bits the layout steps are S81's (`S81.fieldStep`, `S81.shiftStep`, `S81.bitsStep`, copied from `43d8222`),
  so every layout of a class without a wide bit-field is unchanged; `fieldStep_wide`: a wide one starts at the next boundary of T''s
  alignment (`wideAlign`), which the class gets, named or not; `shiftStep_wide`: at bit 0 of its first byte.
- `classLayout_pod`: POD for the purpose of layout is what semantic analysis gives (`pod`), which reads no width: unchanged by wide
  bit-fields, as Clang and GCC lay them out (MODEL.md 10's S82 [D], against the ABI's letter).
- `valueWidth_narrow`, `valueWidth_wide`: a bit-field's value bits are its width, or its type's width when it is wider.
- `bitValue_wide_unsigned`, `bitValue_wide_signed`: a store of a value of its type into a wide bit-field keeps it ([class.bit]/4:
  its values are its type's).
- `decodeField_wide_unsigned`, `decodeField_wide_signed`: the value bits `leafBit` gives a wide bit-field decode to its value, as
  objects created over its bytes read it (`Eval.createdObjCells.partDecoded`).
- `bitPromote_narrow`: for widths at most the type's, the promotion of a converted bit-field is S81's (`Elab.S81.bitPromote`);
  `bitPromote_wide_int`: a wide `int` bit-field promotes to `int`.
- `leafBit_extra`: the extra bits are padding: no leaf gives them, so a byte holding them reads the padding state.
-/
namespace Cxx

namespace S81
def fieldStep (t : Target) (L : Layouts) (acc : Nat × Nat × List Nat × List (Nat × Lookup.ClassId)) (f : Field) :
    Nat × Nat × List Nat × List (Nat × Lookup.ClassId) :=
  let (cur, al, offs, emp) := acc
  let (s, a) := L.sizeAlign t f.ty
  -- S77: a member's alignment-specifiers ([dcl.align]/4; 0 for none, so `max a 0` is its type's)
  let a := max a f.align
  match f.width with
  | none =>
    let mine := L.emptiesOf t f.ty
    let o := avoidEmpty emp mine a (emp.length + 1) (alignUp ((cur + 7) / 8) a)
    ((o + s) * 8, max al a, offs ++ [o], emp ++ mine.map fun (m, c) => (o + m, c))
  | some 0 => (alignUp cur (8 * a), al, offs, emp)
  | some w =>
    let start := if cur / (8 * a) == (cur + w - 1) / (8 * a) then cur else alignUp cur (8 * a)
    (start + w, if f.named then max al a else al, if f.named then offs ++ [start / 8] else offs, emp)

def shiftStep (t : Target) (L : Layouts)
    (acc : (Nat × Nat × List Nat × List (Nat × Lookup.ClassId)) × List Nat) (f : Field) :
    (Nat × Nat × List Nat × List (Nat × Lookup.ClassId)) × List Nat :=
  let (fa, sh) := acc
  let cur := fa.1
  let u := 8 * (L.sizeAlign t f.ty).2
  let sh := match f.width with
    | none => if f.named then sh ++ [0] else sh
    | some 0 => sh
    | some w =>
      if !f.named then sh
      else sh ++ [(if cur / u == (cur + w - 1) / u then cur else alignUp cur u) % 8]
  (fieldStep t L fa f, sh)

def bitsStep (L : Layouts) (acc : List (Option (Nat × Nat)) × Option Nat × Bool) (f : Field) :
    List (Option (Nat × Nat)) × Option Nat × Bool :=
  let (cells, rep, inRun) := acc
  match f.width with
  | none =>
    let base := cells.length
    (cells ++ (L.cellBits f.ty).map (·.map fun (w, r) => (w, r + base)), none, false)
  | some 0 => (cells, none, false)
  | some w =>
    if !f.named then (cells, if inRun then rep else none, true)
    else
      let r := if inRun then rep.getD cells.length else cells.length
      (cells ++ [some (w, r)], some r, true)
end S81

theorem fieldStep_narrow (t : Target) (L : Layouts) (acc : Nat × Nat × List Nat × List (Nat × Lookup.ClassId)) (f : Field)
    (hn : ∀ w, f.width = some w → w ≤ 8 * (L.sizeAlign t f.ty).1) : fieldStep t L acc f = S81.fieldStep t L acc f := by
  obtain ⟨cur, al, offs, emp⟩ := acc
  obtain ⟨ty, width, named, align⟩ := f
  cases width with
  | none => rfl
  | some w =>
    have hw : ¬ (8 * (L.sizeAlign t ty).1 < w) := by have := hn w rfl; simp only at this; omega
    cases w <;> simp only [fieldStep, S81.fieldStep, hw, ↓reduceIte]

theorem foldl_fieldStep_narrow (t : Target) (L : Layouts) : ∀ (fs : List Field) (acc : Nat × Nat × List Nat × List (Nat × Lookup.ClassId)),
    (∀ f ∈ fs, ∀ w, f.width = some w → w ≤ 8 * (L.sizeAlign t f.ty).1) →
      fs.foldl (fieldStep t L) acc = fs.foldl (S81.fieldStep t L) acc
  | [], _, _ => rfl
  | f :: fs, acc, hn => by
    simp only [List.foldl]
    rw [fieldStep_narrow t L acc f (hn f (by simp))]
    exact foldl_fieldStep_narrow t L fs _ (fun g hg => hn g (by simp [hg]))

theorem shiftStep_narrow (t : Target) (L : Layouts) (acc : (Nat × Nat × List Nat × List (Nat × Lookup.ClassId)) × List Nat)
    (f : Field) (hn : ∀ w, f.width = some w → w ≤ 8 * (L.sizeAlign t f.ty).1) : shiftStep t L acc f = S81.shiftStep t L acc f := by
  obtain ⟨fa, sh⟩ := acc
  have e := fieldStep_narrow t L fa f hn
  obtain ⟨ty, width, named, align⟩ := f
  cases width with
  | none => simp only [shiftStep, S81.shiftStep, e]
  | some w =>
    have hw : ¬ (8 * (L.sizeAlign t ty).1 < w) := by have := hn w rfl; simp only at this; omega
    cases w <;> simp only [shiftStep, S81.shiftStep, e, hw, ↓reduceIte, ite_false]

theorem foldl_shiftStep_narrow (t : Target) (L : Layouts) :
    ∀ (fs : List Field) (acc : (Nat × Nat × List Nat × List (Nat × Lookup.ClassId)) × List Nat),
    (∀ f ∈ fs, ∀ w, f.width = some w → w ≤ 8 * (L.sizeAlign t f.ty).1) →
      fs.foldl (shiftStep t L) acc = fs.foldl (S81.shiftStep t L) acc
  | [], _, _ => rfl
  | f :: fs, acc, hn => by
    simp only [List.foldl]
    rw [shiftStep_narrow t L acc f (hn f (by simp))]
    exact foldl_shiftStep_narrow t L fs _ (fun g hg => hn g (by simp [hg]))

theorem bitsStep_same : bitsStep = S81.bitsStep := rfl

/-- A bit-field wider than its type's size in bits starts at the next boundary of the alignment of T' and ends `w` bits on; the
class's alignment is at least T''s, named or not. -/
theorem fieldStep_wide (t : Target) (L : Layouts) (cur al : Nat) (offs : List Nat) (emp : List (Nat × Lookup.ClassId)) (f : Field)
    (w : Nat) (hw : f.width = some w) (hwide : 8 * (L.sizeAlign t f.ty).1 < w) :
    (fieldStep t L (cur, al, offs, emp) f).1 = alignUp cur (8 * wideAlign t L w) + w ∧
      (fieldStep t L (cur, al, offs, emp) f).2.1 = max al (wideAlign t L w) := by
  obtain ⟨ty, width, named, align⟩ := f
  simp only at hw hwide
  subst hw
  cases w with
  | zero => omega
  | succ n => simp only [fieldStep, hwide, ↓reduceIte, and_self]

theorem shiftStep_wide (t : Target) (L : Layouts) (acc : (Nat × Nat × List Nat × List (Nat × Lookup.ClassId)) × List Nat)
    (f : Field) (w : Nat) (hw : f.width = some w) (hwide : 8 * (L.sizeAlign t f.ty).1 < w) (hn : f.named = true) :
    (shiftStep t L acc f).2 = acc.2 ++ [0] := by
  obtain ⟨fa, sh⟩ := acc
  obtain ⟨ty, width, named, align⟩ := f
  simp only at hw hwide hn
  subst hw hn
  cases w with
  | zero => omega
  | succ n => simp only [shiftStep, hwide, ↓reduceIte, Bool.not_true, Bool.false_eq_true]

theorem classLayout_pod (t : Target) (L : Layouts) (id : Lookup.ClassId) (fields : List Field) (standardLayout : Bool)
    (bases : List Lookup.ClassId) (pod dynamic : Bool) (virtualBases : List Nat) (classAlign : Nat) :
    (classLayout t L id fields standardLayout bases pod dynamic virtualBases classAlign).pod = pod := rfl

theorem valueWidth_narrow (t : Target) (L : Layouts) (ty : Ty) (w : Nat) (h : w ≤ L.fieldTypeBits t ty) :
    L.valueWidth t ty w = w := by
  unfold Layouts.valueWidth
  by_cases h0 : L.fieldTypeBits t ty = 0 <;> simp [h0] <;> omega

theorem valueWidth_wide (t : Target) (L : Layouts) (ty : Ty) (w : Nat) (hb : 0 < L.fieldTypeBits t ty)
    (h : L.fieldTypeBits t ty ≤ w) : L.valueWidth t ty w = L.fieldTypeBits t ty := by
  unfold Layouts.valueWidth
  have h0 : L.fieldTypeBits t ty ≠ 0 := by omega
  simp [h0]; omega

theorem bitValue_wide_unsigned (t : Target) (L : Layouts) (b : Basic) (w : Nat) (v : Int) (hs : b.isSigned t = false)
    (hb : 0 < b.bits t) (hw : b.bits t ≤ w) (h0 : 0 ≤ v) (hv : v < 2 ^ b.bits t) : bitValue t L (.basic b) w v = v :=
  bitValue_unsigned t L b w v hs hb h0 (by rw [Nat.min_eq_right hw]; exact hv)

theorem bitValue_wide_signed (t : Target) (L : Layouts) (b : Basic) (w : Nat) (v : Int) (hbool : b ≠ .bool)
    (hs : b.isSigned t = true) (hb : 0 < b.bits t) (hw : b.bits t ≤ w) (hlo : -(2 ^ (b.bits t - 1) : Int) ≤ v)
    (hhi : v < 2 ^ (b.bits t - 1)) : bitValue t L (.basic b) w v = v :=
  bitValue_signed t L b w v hbool hs hb (by rw [Nat.min_eq_right hw]; exact hb)
    (by rw [Nat.min_eq_right hw]; exact hlo) (by rw [Nat.min_eq_right hw]; exact hhi)

theorem decodeField_wide_unsigned (t : Target) (L : Layouts) (b : Basic) (w : Nat) (v : Nat)
    (hr : Repr.reprBasic L (.basic b) = some b) (hbool : b ≠ .bool) (hs : b.isSigned t = false) (hb : 0 < b.bits t)
    (hw : b.bits t ≤ w) (hv : v < 2 ^ b.bits t) :
    Repr.decodeField t L (.basic b) (L.valueWidth t (.basic b) w) (Repr.fieldBits (L.valueWidth t (.basic b) w) (.int v)) =
      .val v := by
  have e : L.valueWidth t (.basic b) w = b.bits t := valueWidth_wide t L (.basic b) w hb hw
  rw [e]
  exact Repr.decodeField_fieldBits_unsigned t L (.basic b) b (b.bits t) v hr hbool hs hb hv

theorem decodeField_wide_signed (t : Target) (L : Layouts) (b : Basic) (w : Nat) (v : Int)
    (hr : Repr.reprBasic L (.basic b) = some b) (hbool : b ≠ .bool) (hs : b.isSigned t = true) (hb : 0 < b.bits t)
    (hw : b.bits t ≤ w) (hlo : -(((2 ^ (b.bits t - 1) : Nat) : Int)) ≤ v) (hhi : v < ((2 ^ (b.bits t - 1) : Nat) : Int)) :
    Repr.decodeField t L (.basic b) (L.valueWidth t (.basic b) w) (Repr.fieldBits (L.valueWidth t (.basic b) w) (.int v)) =
      .val v := by
  have e : L.valueWidth t (.basic b) w = b.bits t := valueWidth_wide t L (.basic b) w hb hw
  rw [e]
  exact Repr.decodeField_fieldBits_signed t L (.basic b) b (b.bits t) v hr hbool hs hb hlo hhi

/-- The extra bits of a bit-field wider than its type are padding bits: its leaf gives none of them. -/
theorem leafBit_extra (t : Target) (L : Layouts) (lf : Repr.Leaf) (sh w i : Nat) (hf : lf.field = some (sh, w))
    (hi : 8 * lf.off + sh + L.valueWidth t lf.ty w ≤ i) : Repr.leafBit t L lf i = none := by
  have : ¬ (i < 8 * lf.off + sh + L.valueWidth t lf.ty w) := by omega
  simp [Repr.leafBit, hf, this]

namespace Elab
namespace S81
def bitPromote (env : Env) (r : R) : R :=
  match r.bit, r.ty with
  | some w, .basic b =>
    if r.cat != .prvalue || !b.isInteger then r else
    let t := env.target
    let signed := b.isSigned t
    let to : Option Basic :=
      if b == .bool || (signed && w ≤ Basic.int.bits t) || (!signed && w < Basic.int.bits t) then some .int
      else if !signed && w ≤ Basic.uint.bits t then some .uint else none
    match to with
    | some p => { e := toInt p b r.e, ty := .basic p, cat := .prvalue }
    | none => { r with bit := none }
  | _, _ => r
end S81

theorem bitPromote_narrow (env : Env) (r : R)
    (h : ∀ w b, r.bit = some w → r.ty = .basic b → w ≤ b.bits env.target) : bitPromote env r = S81.bitPromote env r := by
  rcases r with ⟨e, ty, cat, c, z, bit⟩
  cases bit with
  | none => rfl
  | some w =>
    cases ty with
    | basic b =>
      have hw : w ≤ b.bits env.target := h w b rfl rfl
      unfold bitPromote S81.bitPromote
      simp only [Nat.min_eq_left hw]
      try rfl
    | _ => rfl

/-- A converted `int` bit-field wider than `int` promotes to `int` ([conv.prom]/5: `int` represents all its values, its type's). -/
theorem bitPromote_wide_int (env : Env) (r : R) (w : Nat) (hb : r.bit = some w) (hty : r.ty = .basic .int)
    (hc : r.cat = .prvalue) : (bitPromote env r).ty = .basic .int := by
  rcases r with ⟨e, ty, cat, c, z, bit⟩
  simp only at hb hty hc
  subst hb hty hc
  have hi : (Basic.int.isInteger) = true := rfl
  have hs : Basic.int.isSigned env.target = true := rfl
  have hc : (Cat.prvalue != Cat.prvalue) = false := by decide
  simp [bitPromote, hc, hi, hs, Nat.min_le_right]
end Elab

end Cxx
