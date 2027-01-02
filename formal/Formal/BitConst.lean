import Cxx.Eval.Machine
/-! Bit-fields in constant evaluation and class prvalue conditionals and commas as constant initializers (S49; MODEL.md
9.2 and 14).

- `bitValue_unsigned`, `bitValue_signed`, `bitValue_bool`: the [I] of MODEL.md 14 keeps every value [class.bit]/4
  requires to compare equal: of an unsigned type below `2^w`, of a signed type in `[-2^(w-1), 2^(w-1))`, and every
  value of a `bool` bit-field (S82: `w` the smaller of the width and the type's, its value bits).
- `bitValue_moved`: the move of `bitValue` into `Types.lean` kept its definition (`S48.bitValue`, copied from
  `a812069`'s `Machine.lean`), so the machine's `storeVal` is unchanged; since S82 for widths at most the type's
  (`bitValue_min`: S48's at the smaller of the width and the type's).
- `constCell_old`: where S48's `constCell` (copied as `S48.constCell`) finds a value, today's finds the same, so reads
  of paths with no bit-field are unchanged; `bitVals_nil`, `bitVals_none`: writes with no bit-field are unchanged.
- `constInit_cond`, `constInit_comma`: a class prvalue conditional or comma whose `tempVals` is some, with no pointer
  value, is constant initialization.
- `scalar_val`, `scalar_ptr_none`: a temporary's scalar (`CScalar`) gives back the value it was made from, and a pointer
  value is one unless it points into another temporary created within the evaluation. -/
namespace Cxx

namespace S48
def bitValue (t : Target) (L : Layouts) (ty : Ty) (w : Nat) (v : Int) : Int :=
  let b := match ty with
    | .basic b => b
    | .enumT id => (L.enums.lookup id).getD .int
    | _ => .int
  if b == .bool || w == 0 then v
  else
    let m : Int := 2 ^ w
    let r := v.emod m
    if b.isSigned t && r ≥ m / 2 then r - m else r
end S48

/-- S82: `bitValue` is S48's at the smaller of the width and the width of the bit-field's type, the extra bits of a bit-field
wider than its type being padding bits ([class.bit]/1). -/
theorem bitValue_min (t : Target) (L : Layouts) (b : Basic) (w : Nat) (v : Int) (hb : 0 < b.bits t) :
    bitValue t L (.basic b) w v = S48.bitValue t L (.basic b) (min w (b.bits t)) v := by
  simp only [bitValue, S48.bitValue]
  by_cases h1 : (b == .bool) = true
  · simp [h1]
  · have hw : (w == 0) = (min w (b.bits t) == 0) := by
      cases w with
      | zero => simp
      | succ n => simp; omega
    simp only [h1, Bool.false_or, hw]

/-- S82: for widths at most the type's, `bitValue` is S48's (and S81's: unchanged from S48 to S81), so every store the machine
and constant evaluation made before S82 is unchanged. -/
theorem bitValue_moved (t : Target) (L : Layouts) (b : Basic) (w : Nat) (v : Int) (hb : 0 < b.bits t) (hw : w ≤ b.bits t) :
    bitValue t L (.basic b) w v = S48.bitValue t L (.basic b) w v := by
  rw [bitValue_min t L b w v hb, Nat.min_eq_left hw]

theorem bitValue_bool (t : Target) (L : Layouts) (w : Nat) (v : Int) : bitValue t L (.basic .bool) w v = v := by
  have : (Basic.bool == Basic.bool) = true := by decide
  simp [bitValue, this]

theorem S48.bitValue_unsigned (t : Target) (L : Layouts) (b : Basic) (w : Nat) (v : Int) (hs : b.isSigned t = false)
    (h0 : 0 ≤ v) (hw : v < 2 ^ w) : S48.bitValue t L (.basic b) w v = v := by
  simp only [S48.bitValue, hs, Bool.false_and]
  split
  · rfl
  · simp only [Bool.false_eq_true, ite_false]
    exact Int.emod_eq_of_lt h0 hw

theorem S48.bitValue_signed (t : Target) (L : Layouts) (b : Basic) (w : Nat) (v : Int) (hb : b ≠ .bool) (hs : b.isSigned t = true)
    (hw : 0 < w) (hlo : -(2 ^ (w - 1) : Int) ≤ v) (hhi : v < 2 ^ (w - 1)) : S48.bitValue t L (.basic b) w v = v := by
  have hb' : (b == .bool) = false := by
    cases b <;> first | exact absurd rfl hb | rfl
  have hw' : (w == 0) = false := by
    cases w with
    | zero => omega
    | succ n => rfl
  have hm : (2 : Int) ^ w = 2 * 2 ^ (w - 1) := by
    obtain ⟨n, rfl⟩ : ∃ n, w = n + 1 := ⟨w - 1, by omega⟩
    simp [Int.pow_succ, Int.mul_comm]
  have hp : (0 : Int) < 2 ^ (w - 1) := Int.pow_pos (by decide)
  have hdiv : (2 : Int) ^ w / 2 = 2 ^ (w - 1) := by rw [hm]; omega
  simp only [S48.bitValue, hb', hw', Bool.false_or, Bool.false_eq_true, ite_false, hs, Bool.true_and, hdiv]
  by_cases hv : 0 ≤ v
  · have : v.emod (2 ^ w) = v := Int.emod_eq_of_lt hv (by omega)
    rw [this]; simp; omega
  · have : v.emod (2 ^ w) = v + 2 ^ w := by
      have h1 : v.emod (2 ^ w) = (v + 2 ^ w).emod (2 ^ w) := by
        show v % (2 ^ w) = (v + 2 ^ w) % (2 ^ w)
        exact Int.emod_eq_add_self_emod
      rw [h1]
      exact Int.emod_eq_of_lt (by omega) (by omega)
    rw [this]
    have : ¬ (v + 2 ^ w < 2 ^ (w - 1)) := by omega
    simp [this]

theorem bitValue_unsigned (t : Target) (L : Layouts) (b : Basic) (w : Nat) (v : Int) (hs : b.isSigned t = false)
    (hb : 0 < b.bits t) (h0 : 0 ≤ v) (hw : v < 2 ^ min w (b.bits t)) : bitValue t L (.basic b) w v = v := by
  rw [bitValue_min t L b w v hb]; exact S48.bitValue_unsigned t L b _ v hs h0 hw

theorem bitValue_signed (t : Target) (L : Layouts) (b : Basic) (w : Nat) (v : Int) (hb : b ≠ .bool) (hs : b.isSigned t = true)
    (hb0 : 0 < b.bits t) (hw : 0 < min w (b.bits t)) (hlo : -(2 ^ (min w (b.bits t) - 1) : Int) ≤ v)
    (hhi : v < 2 ^ (min w (b.bits t) - 1)) : bitValue t L (.basic b) w v = v := by
  rw [bitValue_min t L b w v hb0]; exact S48.bitValue_signed t L b _ v hb hs hw hlo hhi

namespace Elab
namespace S48
/-- S48's `constCell` (before S49), copied from `a812069`. -/
def constCell (L : Layouts) : Ty → List (List Nat × CVal) → List Nat → List Nat → Option CVal
  | .array _ et n, inits, i :: rest, done =>
    if i < n then constCell L et inits rest (i :: done) else none
  | .array .., _, [], _ => none
  | .classT c, inits, k :: rest, done =>
    match L.cls? c with
    | some cl =>
      let pre := done.reverse
      let active := (inits.findSome? fun (p, _) => if pre.isPrefixOf p then p[pre.length]? else none).getD 0
      if cl.isUnion && k != active then none
      else match cl.members[k]?, cl.widths[k]? with
        | some mt, none | some mt, some none => constCell L mt inits rest (k :: done)
        | _, _ => none
    | none => none
  | .classT _, _, [], _ => none
  | t, inits, [], done => some ((inits.lookup done.reverse).getD (CVal.zeroOf t))
  | _, _, _ :: _, _ => none
end S48

/-- S57: a prefix of a list that is not the list is shorter. -/
theorem prefix_length_lt {pre p : List Nat} (h : pre.isPrefixOf p = true) (hne : p ≠ pre) : pre.length < p.length := by
  have hp : pre <+: p := List.isPrefixOf_iff_prefix.mp h
  rcases Nat.lt_or_ge pre.length p.length with hl | hl
  · exact hl
  · exact absurd (hp.eq_of_length (Nat.le_antisymm hp.length_le hl)).symm hne

/-- S57: without a record at the union's own path (`CVal.unionRec`), `unionActive` is the rule before S57: the member of the
last write below the union, or its first. -/
theorem unionActive_old (inits : List (List Nat × CVal)) (pre : List Nat) (h : ∀ pv ∈ inits, pv.1 ≠ pre) :
    unionActive inits pre =
      some ((inits.findSome? fun (p, _) => if pre.isPrefixOf p then p[pre.length]? else none).getD 0) := by
  induction inits with
  | nil => simp [unionActive]
  | cons pv rest ih =>
    obtain ⟨p, v⟩ := pv
    have hp : p ≠ pre := h (p, v) (by simp)
    have ih' := ih (fun x hx => h x (by simp [hx]))
    unfold unionActive at ih' ⊢
    by_cases hpre : pre.isPrefixOf p = true
    · have hlt := prefix_length_lt hpre hp
      have hp' : pre <+: p := List.isPrefixOf_iff_prefix.mp hpre
      simp [List.findSome?_cons, hpre, hp', Nat.not_le.mpr hlt, hlt]
    · have hp' : ¬ pre <+: p := fun x => hpre (List.isPrefixOf_iff_prefix.mpr x)
      simp only [Bool.not_eq_true] at hpre
      simpa [List.find?_cons, List.findSome?_cons, hpre, hp'] using ih'

/-- (S57: for values without a union's record at a class path on the way, `hu`; before S57 no value was at such a path.) -/
theorem constCell_old (L : Layouts) (ty : Ty) (vals : List (List Nat × CVal)) (path done : List Nat) (v : CVal)
    (hu : ∀ pv ∈ vals, ∀ n, n < path.length → pv.1 ≠ done.reverse ++ path.take n)
    (h : S48.constCell L ty vals path done = some v) : constCell L ty vals path done = some v := by
  induction path generalizing ty done with
  | nil => cases ty <;> simp_all [S48.constCell, constCell]
  | cons k rest ih =>
    have hu' : ∀ pv ∈ vals, ∀ n, n < rest.length → pv.1 ≠ (k :: done).reverse ++ rest.take n := by
      intro pv hpv n hn
      have := hu pv hpv (n + 1) (by simp; omega)
      simpa using this
    cases ty with
    | array c et n =>
      unfold S48.constCell at h; unfold constCell
      split at h
      · rename_i hk; rw [if_pos hk]; exact ih _ _ hu' h
      · simp at h
    | classT c =>
      unfold S48.constCell at h; unfold constCell
      have ha := unionActive_old vals done.reverse (fun pv hpv => by simpa using hu pv hpv 0 (by simp))
      cases hc : L.cls? c with
      | none => simp [hc] at h
      | some cl =>
        simp only [hc, ha] at h ⊢
        split at h
        · simp at h
        · rename_i hcond
          rw [if_neg (by
            intro hc2; apply hcond
            simp only [Bool.and_eq_true, bne_iff_ne, ne_eq, Option.some.injEq] at hc2 ⊢
            exact ⟨hc2.1, fun e => hc2.2 e.symm⟩)]
          split at h
          · rename_i mt _ hm _; rw [hm]; exact ih _ _ hu' h
          · rename_i mt _ hm _; rw [hm]; exact ih _ _ hu' h
          · simp at h
    | _ => simp [S48.constCell] at h

theorem bitVals_nil (t : Target) (L : Layouts) (ty : Ty) : bitVals t L ty [] = [] := rfl

theorem bitVals_none (t : Target) (L : Layouts) (ty : Ty) (vals : List (List Nat × CVal))
    (h : ∀ pv ∈ vals, L.bitFieldAt ty pv.1 = none) : bitVals t L ty vals = vals := by
  induction vals with
  | nil => rfl
  | cons pv rest ih =>
    obtain ⟨p, v⟩ := pv
    have hp := h (p, v) (by simp)
    simp only [bitVals, List.map_cons] at *
    rw [ih (fun q hq => h q (by simp [hq]))]
    cases v <;> simp_all

/-- No write is a pointer value. -/
def noPtr (vs : List (List Nat × CVal)) : Prop := ∀ pv ∈ vs, ∀ q, pv.2 ≠ .ptr q

theorem constInit_cond (t : Target) (L : Layouts) (consts : Consts) (fuel : Nat) (c a b : TExpr)
    (vs : List (List Nat × CVal)) (hv : tempVals t L consts (.cond false c a b) = some vs) (hp : noPtr vs) :
    constInit t L consts (fuel + 1) (.cond false c a b) = true := by
  simp only [constInit, hv, Option.any_some, Bool.or_eq_true]
  right
  rw [List.all_eq_true]
  intro ⟨p, v⟩ hpv
  cases v with
  | ptr q => exact absurd rfl (hp _ hpv q)
  | _ => rfl

theorem constInit_comma (t : Target) (L : Layouts) (consts : Consts) (fuel : Nat) (a b : TExpr)
    (vs : List (List Nat × CVal)) (hv : tempVals t L consts (.comma a b) = some vs) (hp : noPtr vs) :
    constInit t L consts (fuel + 1) (.comma a b) = true := by
  simp only [constInit, hv, Option.any_some, Bool.or_eq_true]
  right
  rw [List.all_eq_true]
  intro ⟨p, v⟩ hpv
  cases v with
  | ptr q => exact absurd rfl (hp _ hpv q)
  | _ => rfl

/-- A temporary's scalar gives back the constant value it was made from (S49: pointers included). -/
theorem scalar_val (x : CVal) (sc : CScalar) (h : x.scalar? = some sc) : sc.val = x := by
  cases x with
  | int v => simp [CVal.scalar?] at h; subst h; rfl
  | memPtr m => simp [CVal.scalar?] at h; subst h; rfl
  | ptr p =>
    cases p with
    | null => simp [CVal.scalar?] at h; subst h; rfl
    | fn _ => simp [CVal.scalar?] at h
    | elem a i n single =>
      obtain ⟨r, path⟩ := a
      cases r <;> simp [CVal.scalar?, CRoot.base?] at h <;> subst h <;> rfl

/-- A pointer value is a temporary's scalar exactly when it does not point into a temporary created within the
evaluation (S49) and (S92) is no pointer to function. -/
theorem scalar_ptr_none (p : CPtr) :
    (CVal.ptr p).scalar? = none ↔ (∃ a i n s, p = .elem a i n s ∧ a.root.isTemp = true) ∨ (∃ f, p = .fn f) := by
  cases p with
  | null => simp [CVal.scalar?]
  | fn _ => simp [CVal.scalar?]
  | elem a i n single =>
    obtain ⟨r, path⟩ := a
    cases r <;> simp [CVal.scalar?, CRoot.base?, CRoot.isTemp]

end Elab
end Cxx
