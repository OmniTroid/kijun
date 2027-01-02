import Cxx.Eval.Machine
/-! Object representations of scalar objects (S80; [basic.types.general]/2, [basic.fundamental]/3, /5, /6, /10, /12, [dcl.enum]/9,
[conv.lval]/3, [bit.cast]/2; MODEL.md 9.1's S80 [D] and [I]s, 10). The cheap properties of the pure module (`Repr.lean`):

- `leBytes_length`, `natBytes_length`, `encode_length`: `encode` gives `sizeof` bytes for every scalar type and every cell.
- `fold_leBytes`, `bytesNat_natBytes`: the bytes of a natural number below 2^(8n) give it back, in either byte order.
- `natBytes_head`, `natBytes_lt`: little-endian, byte 0 is the value modulo 256; every byte is below 256.
- `decode_encode_unsigned`, `decode_encode_signed`, `decode_encode_bool`, `decode_encode_float`: `decode (encode v) = v` for the
  values of the integer types (enumerations through their underlying types), `bool` and the floating-point formats.
- `encode_byte0`, `byteValue_congruent`: the value a glvalue of type `char` or `unsigned char` reads of byte 0 of an integer,
  `bool` or enumeration object is the value of that type congruent to the object's value ([conv.lval]/3.4, CWG2901): the
  policy's byte order meets the draft's rule where the draft gives one.
- `decode_opaque`: bytes one of which is opaque, and none indeterminate, give no value (a pointer's, ended storage; S81 restated),
  `decode_indet`: one of which is indeterminate an indeterminate value ([basic.indet]/1's rule, S81).

And of the machine's use (`Machine.lean`, S80 steps 3 to 5):

- `decodesAt_indet`, `decodesAt_err`, `decodesAt_class`: `viewChoose`'s cases of bytes all indeterminate or all erroneous (`bytesState`
  0 and 1) are S76's, and objects of class types are created as S76 created them only in those cases (S81 restated).
- `createdCells_val`, `createdCells_opaque`, `createdCells_invalid`: a creation over bytes with a value representation gives the
  decoded value, over a region with an opaque byte keeps S76's mark (`Alloc.repr`), and a `bool` over a byte other than 0 and 1 holds
  that byte, which `invalidBool` finds when read.
- `invalidBool_other`, `reprWanted_not_char`, `reprWanted_scalar`, `typeAccess_s79`: the new paths of `readAt`, `readCarry` and
  `copyCells` are taken only for `char` and `unsigned char` glvalues on objects `typeAccess` calls `.repr` (or of class and array types)
  and for `bool` cells, and `typeAccess` itself, with its `.same`, `.value` and `.bad` cases, is S79's.
-/
namespace Cxx.Repr

theorem leBytes_length (n x : Nat) : (leBytes n x).length = n := by
  induction n generalizing x with
  | zero => rfl
  | succ n ih => simp [leBytes, ih]

theorem natBytes_length (t : Target) (n x : Nat) : (natBytes t n x).length = n := by
  unfold natBytes; split <;> simp [leBytes_length]

theorem encode_length (t : Target) (L : Layouts) (ty : Ty) (s : Scalar) :
    (encode t L ty s).length = size t L ty := by
  unfold encode
  split <;> simp [natBytes_length]

/-- The little-endian fold of `leBytes n x` is `x` modulo 2^(8n). -/
theorem fold_leBytes (n x : Nat) :
    (leBytes n x).foldr (fun b acc => b + 256 * acc) 0 = x % 256 ^ n := by
  induction n generalizing x with
  | zero => simp [leBytes, Nat.mod_one]
  | succ n ih =>
    simp only [leBytes, List.foldr_cons, ih]
    rw [Nat.pow_succ', Nat.mod_mul]

theorem bytesNat_natBytes (t : Target) (n x : Nat) (h : x < 256 ^ n) :
    bytesNat t (natBytes t n x) = x := by
  unfold bytesNat natBytes
  cases t.littleEndian <;> simp [fold_leBytes, Nat.mod_eq_of_lt h]

theorem natBytes_head (t : Target) (n x : Nat) (hl : t.littleEndian = true) :
    (natBytes t (n + 1) x).head? = some (x % 256) := by
  simp [natBytes, hl, leBytes]

theorem natBytes_lt (t : Target) (n x : Nat) : ∀ b ∈ natBytes t n x, b < 256 := by
  have : ∀ n x, ∀ b ∈ leBytes n x, b < 256 := by
    intro n; induction n with
    | zero => simp [leBytes]
    | succ n ih => intro x b hb; simp [leBytes] at hb; rcases hb with h | h; omega; exact ih _ _ h
  unfold natBytes; split
  · exact this n x
  · intro b hb; exact this n x b (List.mem_reverse.mp hb)


theorem pow_eq (n : Nat) : (2 : Nat) ^ (8 * n) = 256 ^ n := by
  rw [Nat.pow_mul]

/-- The bytes `encode` gives for a value, as values. -/
theorem encode_int (t : Target) (L : Layouts) (ty : Ty) (b : Basic) (v : Int) (hb : reprBasic L ty = some b) :
    encode t L ty (.int v) = (natBytes t (size t L ty) (repOf b (size t L ty) v)).map .val := by
  simp [encode, hb]

theorem map_byteNat (ns : List Nat) : (ns.map Byte.val).map byteNat = ns := by
  induction ns with
  | nil => rfl
  | cons y ys ih => simp_all [byteNat]

theorem all_isVal (ns : List Nat) : (ns.map Byte.val).all isVal = true := by
  induction ns with
  | nil => rfl
  | cons y ys ih => simp_all [isVal]

theorem decode_vals (t : Target) (L : Layouts) (ty : Ty) (b : Basic) (ns : List Nat) (hb : reprBasic L ty = some b)
    (hn : ns.length = size t L ty) (hpos : 0 < size t L ty) :
    decode t L ty (ns.map .val) =
      (let x := bytesNat t ns
       if b == .bool then (if x ≤ 1 then .val x else .invalid x)
       else if b.isFloating then .val x
       else if b.isSigned t && x ≥ 2 ^ (8 * size t L ty - 1) then .val (x - 2 ^ (8 * size t L ty)) else .val x) := by
  obtain ⟨y, ys, rfl⟩ : ∃ y ys, ns = y :: ys := by
    cases ns with
    | nil => simp at hn; omega
    | cons y ys => exact ⟨y, ys, rfl⟩
  have h0 : (size t L ty == 0) = false := by simp; omega
  have hi : ((y :: ys).map Byte.val).any (· == .indet) = false := by simp
  have ho : ((y :: ys).map Byte.val).any (· == .opaque) = false := by simp
  have he : ((y :: ys).map Byte.val).any (· == .err) = false := by simp
  simp only [decode, hb, List.length_map, hn, bne_self_eq_false, Bool.false_or, h0, hi, ho, he, map_byteNat]
  rfl

theorem cast_pow2 (k : Nat) : ((2 : Int) ^ k) = (((2 : Nat) ^ k : Nat) : Int) := by
  simp

theorem emod_neg_add (v m : Int) (_hm : 0 < m) (h0 : -m ≤ v) (hv : v < 0) : v % m = v + m := by
  have : (v + m) % m = v % m := Eq.symm Int.emod_eq_add_self_emod
  rw [← this]; exact Int.emod_eq_of_lt (by omega) (by omega)

/-- `decode` gives back the value `encode` represents, for an unsigned integer type (a value of its range). -/
theorem decode_encode_unsigned (t : Target) (L : Layouts) (ty : Ty) (b : Basic) (v : Int) (hb : reprBasic L ty = some b)
    (hf : b.isFloating = false) (hbool : b ≠ .bool) (hs : b.isSigned t = false) (hpos : 0 < size t L ty)
    (h0 : 0 ≤ v) (h1 : v < ((2 ^ (8 * size t L ty) : Nat) : Int)) :
    decode t L ty (encode t L ty (.int v)) = .val v := by
  rw [encode_int t L ty b v hb]
  have he : v.emod (2 ^ (8 * size t L ty)) = v := by
    rw [cast_pow2]; exact Int.emod_eq_of_lt h0 h1
  have hlt : (repOf b (size t L ty) v) < 256 ^ size t L ty := by
    simp only [repOf, hf, Bool.false_eq_true, ↓reduceIte, he]; rw [← pow_eq]; omega
  rw [decode_vals t L ty b _ hb (natBytes_length _ _ _) hpos, bytesNat_natBytes t _ _ hlt]
  have hbb : (b == .bool) = false := by cases b <;> first | rfl | exact absurd rfl hbool
  have hr : repOf b (size t L ty) v = v.toNat := by simp only [repOf, hf, he]; rfl
  simp only [hbb, hf, hs, hr, Bool.false_eq_true, ↓reduceIte, Bool.false_and]
  congr 1; omega

/-- The same for a signed integer type: a value from -2^(N-1) to 2^(N-1) - 1. -/
theorem decode_encode_signed (t : Target) (L : Layouts) (ty : Ty) (b : Basic) (v : Int) (hb : reprBasic L ty = some b)
    (hf : b.isFloating = false) (hbool : b ≠ .bool) (hs : b.isSigned t = true) (hpos : 0 < size t L ty)
    (h0 : -(((2 ^ (8 * size t L ty - 1) : Nat) : Int)) ≤ v) (h1 : v < ((2 ^ (8 * size t L ty - 1) : Nat) : Int)) :
    decode t L ty (encode t L ty (.int v)) = .val v := by
  rw [encode_int t L ty b v hb, decode_vals t L ty b _ hb (natBytes_length _ _ _) hpos]
  generalize hn : size t L ty = n at *
  generalize hM : 2 ^ (8 * n - 1) = M at *
  have hMpos : 0 < M := by rw [← hM]; exact Nat.two_pow_pos _
  have hm : (2 : Nat) ^ (8 * n) = 2 * M := by rw [← hM, ← Nat.pow_succ']; congr 1; omega
  have key : (2 : Int) ^ (8 * n) = ((2 * M : Nat) : Int) := by rw [← hm]; simp
  have hr : repOf b n v = (v % ((2 * M : Nat) : Int)).toNat := by simp [repOf, hf, key]; rfl
  have hlt : (repOf b n v) < 256 ^ n := by
    rw [hr, ← pow_eq, hm]
    have := Int.emod_lt_of_pos v (b := ((2 * M : Nat) : Int)) (by push_cast; omega)
    omega
  rw [bytesNat_natBytes t _ _ hlt]
  have hbb : (b == .bool) = false := by cases b <;> first | rfl | exact absurd rfl hbool
  simp only [hbb, hf, hs, hr, Bool.false_eq_true, ↓reduceIte, Bool.true_and, key]
  by_cases hv : 0 ≤ v
  · have he : v % (((2 * M : Nat)) : Int) = v := Int.emod_eq_of_lt hv (by push_cast; omega)
    rw [he]
    have : ¬ (v.toNat ≥ M) := by omega
    simp only [this, decide_false, Bool.false_eq_true, ↓reduceIte]; congr 1; omega
  · have he := emod_neg_add v ((2 * M : Nat) : Int) (by push_cast; omega) (by push_cast; omega) (by omega)
    rw [he]
    have : (v + ((2 * M : Nat) : Int)).toNat ≥ M := by push_cast; omega
    simp only [this, decide_true, ↓reduceIte]; congr 1; push_cast; omega

/-- `bool`: the policy's bytes 0 and 1 give back `false` and `true`. -/
theorem decode_encode_bool (t : Target) (L : Layouts) (ty : Ty) (v : Int) (hb : reprBasic L ty = some .bool)
    (hn : size t L ty = 1) (hv : v = 0 ∨ v = 1) :
    decode t L ty (encode t L ty (.int v)) = .val v := by
  have hlt : repOf .bool 1 v < 256 ^ 1 := by rcases hv with rfl | rfl <;> decide
  rw [encode_int t L ty .bool v hb, decode_vals t L ty .bool _ hb (natBytes_length _ _ _) (by omega), hn,
    bytesNat_natBytes t _ _ hlt]
  rcases hv with rfl | rfl <;> simp [repOf, Basic.isSigned, Basic.isFloating] <;> rfl

/-- A floating-point type: an encoding of `N` bits gives back itself. -/
theorem decode_encode_float (t : Target) (L : Layouts) (ty : Ty) (b : Basic) (v : Int) (hb : reprBasic L ty = some b)
    (hf : b.isFloating = true) (hpos : 0 < size t L ty) (h0 : 0 ≤ v) (h1 : v < ((256 ^ size t L ty : Nat) : Int)) :
    decode t L ty (encode t L ty (.int v)) = .val v := by
  have hr : repOf b (size t L ty) v = v.toNat := by simp [repOf, hf]
  have hlt : repOf b (size t L ty) v < 256 ^ size t L ty := by rw [hr]; omega
  rw [encode_int t L ty b v hb, decode_vals t L ty b _ hb (natBytes_length _ _ _) hpos, bytesNat_natBytes t _ _ hlt]
  have hbb : (b == .bool) = false := by cases b <;> simp_all [Basic.isFloating] <;> rfl
  simp only [hbb, hf, hr, Bool.false_eq_true, ↓reduceIte]
  congr 1; omega

/-- `convertInt` to an integer type depends only on the value modulo 2^N. -/
theorem convertInt_emod (t : Target) (to : Basic) (x : Int) (hto : to ≠ .bool) :
    convertInt t to (x % (2 ^ to.bits t)) = convertInt t to x := by
  have hbb : (to == .bool) = false := by cases to <;> first | rfl | exact absurd rfl hto
  have he : (x % 2 ^ to.bits t).emod (2 ^ to.bits t) = x.emod (2 ^ to.bits t) := Int.emod_emod x _
  simp only [convertInt, hbb, Bool.false_eq_true, ↓reduceIte, he]

/-- Byte 0 of an integer, `bool` or enumeration value's object representation, little-endian: its value modulo 256 ... -/
theorem encode_byte0 (t : Target) (L : Layouts) (ty : Ty) (b : Basic) (v : Int) (n : Nat) (hb : reprBasic L ty = some b)
    (hf : b.isFloating = false) (hl : t.littleEndian = true) (hn : size t L ty = n + 1) :
    (encode t L ty (.int v)).head? = some (.val (v % 256).toNat) := by
  rw [encode_int t L ty b v hb, hn]
  have : (v % 2 ^ (8 * (n + 1))) % 256 = v % 256 := by
    have hd : (256 : Int) ∣ 2 ^ (8 * (n + 1)) := by
      rw [show 8 * (n + 1) = 8 + 8 * n by omega, Int.pow_add]; exact Int.dvd_mul_right _ _
    exact Int.emod_emod_of_dvd v hd
  simp only [repOf, hf, Bool.false_eq_true, ↓reduceIte, List.map_cons, natBytes, hl, leBytes, List.head?_cons]
  congr 2
  have hp : (0 : Int) < 2 ^ (8 * (n + 1)) := Int.pow_pos (by decide)
  have h0 : 0 ≤ v % 2 ^ (8 * (n + 1)) := Int.emod_nonneg _ (by omega)
  have hf' : v.emod (2 ^ (8 * (n + 1))) = v % 2 ^ (8 * (n + 1)) := rfl
  rw [hf']; omega

/-- ... so the value a glvalue of type `char` or `unsigned char` reads of it is the value of that type congruent to the object's
value modulo 2^8: [conv.lval]/3.4's congruence for an integer type `to` (CWG2901), which the policy's byte order meets. -/
theorem byteValue_congruent (t : Target) (to : Basic) (v : Int) (h8 : to.bits t = 8) (hto : to ≠ .bool) :
    byteValue t to (.val (v % 256).toNat) = .val (convertInt t to v) := by
  simp only [byteValue]
  have h0 : 0 ≤ v % 256 := Int.emod_nonneg _ (by decide)
  rw [show (((v % 256).toNat : Nat) : Int) = v % 256 by omega, ← convertInt_emod t to v hto, h8]
  rfl

end Cxx.Repr

namespace Cxx.Repr

/-- `decode` of bytes one of which is opaque, and none indeterminate, gives no value (S81: restated, an indeterminate byte making
the value indeterminate by [basic.indet]/1's rule). -/
theorem decode_opaque (t : Target) (L : Layouts) (ty : Ty) (bs : List Byte) (h : Byte.opaque ∈ bs) (hi : Byte.indet ∉ bs) :
    decode t L ty bs = .opaque := by
  unfold decode
  split
  · rfl
  · have hi' : bs.any (· == .indet) = false := by
      rw [List.any_eq_false]; intro b hb hb'; exact hi (by simp at hb'; exact hb' ▸ hb)
    have ho : bs.any (· == .opaque) = true := List.any_eq_true.mpr ⟨_, h, by decide⟩
    simp only [hi', ho]
    split <;> simp

/-- S81: `decode` of bytes one of which is indeterminate gives an indeterminate value, whatever the others ([basic.indet]/1). -/
theorem decode_indet (t : Target) (L : Layouts) (ty : Ty) (b : Basic) (bs : List Byte) (hb : reprBasic L ty = some b)
    (hn : bs.length = size t L ty) (hpos : 0 < size t L ty) (h : Byte.indet ∈ bs) :
    decode t L ty bs = .indet := by
  have h0 : (size t L ty == 0) = false := by simp; omega
  have hi : bs.any (· == .indet) = true := List.any_eq_true.mpr ⟨_, h, by decide⟩
  simp [decode, hb, hn, h0, hi]

end Cxx.Repr

namespace Cxx.Eval

/-- `viewChoose`'s S76 cases are unchanged: over bytes all indeterminate (`bytesState` 0) or all erroneous (1) the created objects
get no decoded value, nor do objects of a class type. -/
theorem decodesAt_indet (L : Layouts) (T : Ty) : decodesAt L 0 T = false := rfl
theorem decodesAt_err (L : Layouts) (T : Ty) : decodesAt L 1 T = false := rfl
/-- S81 (restated): objects of a class type are created as S76 created them only over bytes all indeterminate or all erroneous;
otherwise each scalar subobject gets its decoded value (`createdObjCells`). -/
theorem decodesAt_class (L : Layouts) (st : Nat) (c : Lookup.ClassId) : decodesAt L st (.classT c) = (st == 2) := by
  simp [decodesAt, Repr.reprBasic]

/-- A created object of a scalar type over bytes with a value representation gets that value (`createdCells`, reading (a),
MODEL.md 9.4's S80 [I]) ... -/
theorem createdCells_val (t : Target) (L : Layouts) (T : Ty) (bytes : List Repr.Byte) (cnt k : Nat) (v : Int) (hk : k < cnt)
    (h : Repr.decode t L T ((bytes.drop (k * Repr.size t L T)).take (Repr.size t L T)) = .val v) :
    (createdCells t L T bytes cnt)[k]? = some (some (.int v), false, false) := by
  simp [createdCells, hk, h]

/-- ... and over a region with an opaque byte keeps S76's mark (`Alloc.repr`, its read a stop). -/
theorem createdCells_opaque (t : Target) (L : Layouts) (T : Ty) (bytes : List Repr.Byte) (cnt k : Nat) (hk : k < cnt)
    (h : Repr.Byte.opaque ∈ (bytes.drop (k * Repr.size t L T)).take (Repr.size t L T))
    (hi : Repr.Byte.indet ∉ (bytes.drop (k * Repr.size t L T)).take (Repr.size t L T)) :
    (createdCells t L T bytes cnt)[k]? = some (none, true, true) := by
  simp [createdCells, hk, Repr.decode_opaque _ _ _ _ h hi]

/-- A `bool` over a byte that is no value representation of `bool` holds that byte's value, which `invalidBool` finds (its read
undefined, [conv.lval]/3.3) ... -/
theorem createdCells_invalid (t : Target) (L : Layouts) (T : Ty) (bytes : List Repr.Byte) (cnt k x : Nat) (hk : k < cnt)
    (h : Repr.decode t L T ((bytes.drop (k * Repr.size t L T)).take (Repr.size t L T)) = .invalid x) :
    (createdCells t L T bytes cnt)[k]? = some (some (.int x), false, false) := by
  simp [createdCells, hk, h]

/-- ... and no cell of another type than `bool` is invalid, so `readAt` and `copyCells` are unchanged for them. -/
theorem invalidBool_other (ty : Ty) (v : Val) (h : unqual ty ≠ .basic .bool) : invalidBool ty v = false := by
  cases v <;> simp [invalidBool, h]

/-- A read through a glvalue of a type other than `char` and `unsigned char`, or of a narrow character object (S70's `.value`), or
of an object `typeAccess` calls similar, does not read the representation: `readAt` and `readCarry` are S79's for it. -/
theorem reprWanted_not_char (ty here : Ty) (h : accessChar (unqual ty) = false) : reprWanted ty here = false := by
  simp [reprWanted, h]

theorem reprWanted_scalar (ty here : Ty) (hc : ∀ c, here ≠ .classT c) (ha : ∀ b e n, here ≠ .array b e n)
    (hr : ∀ b e rv, here ≠ .ref b e rv) (h : typeAccess ty here ≠ .repr) : reprWanted ty here = false := by
  unfold reprWanted
  cases here <;> simp_all

/-- `typeAccess` is S79's: S80 changed no case of it (only what `checkAccess`, `readAt` and `readCarry` do with `.repr`). -/
def S79.typeAccess (tref tobj : Ty) : TypeAccess :=
  if Overload.similar (unqual tref) (unqual tobj) then .same
  else match unqual tref, unqual tobj with
    | .basic r, .basic o =>
      if correspondingB o == some r then .value
      else if accessChar (.basic r) then (if narrowCharB o then .value else .repr)
      else .bad
    | r, _ => if accessChar r then .repr else .bad

theorem typeAccess_s79 (tref tobj : Ty) : typeAccess tref tobj = S79.typeAccess tref tobj := rfl

end Cxx.Eval
