import Cxx.Eval.Const
import Cxx.Sema.Sequencing
/-! [basic.indet]/2 for indeterminate and erroneous values of unsigned ordinary character type (S72; MODEL.md 9.1's S72 [D]
and [I]s). The cheap properties:

- `ucharLike_uchar`, `ucharLike_char_signed`, `ucharLike_int`, `carryIf_not`, `carry_intConv`, `discard_not`: semantic
  analysis writes `TExpr.ucharValue` only where the type is an unsigned ordinary character type (MODEL.md 9.1's S72 [I]: `char`
  only when its underlying type is `unsigned char`, never on the target `lp64`), and not through a conversion from another
  type; a program without such a type keeps its tree, so every new path of the machine is not taken.
- `kids_ucharValue`, `seq_ucharValue`, `numberExt_ucharValue`: the node is its operand for `TExpr.kids`, the sequencing step and
  the numbering of extended temporaries.
- `carryCell_indet`, `carryCell_erroneous`, `carryCell_value`: a marked read gives `.unset true` for an indeterminate cell,
  `.unset false` for a cell without a value, the value otherwise (`readCarry`).
- `place_unset`, `indetCells_unset_true`, `indetCells_unset_false`, `indetCells_int`, `indetCells_ptr`, `stored_indet`,
  `stored_erroneous`: storing a carried value leaves the cell without a value and marks it indeterminate exactly for an
  indeterminate one (`storeVal`), so a later marked read gives it back (`roundtrip_indet`, `roundtrip_erroneous`); a value
  that is not carried marks nothing, as before S72.
- `asInt_unset`, `unsetStop_indet`, `unsetStop_erroneous`, `noUnset_int`, `indetUCharRead_undefined`: a conversion or any other
  use of a carried value is undefined for an indeterminate one and erroneous for an erroneous one; an unmarked read of an
  indeterminate unsigned char is undefined (`readAt`).
- `copyCells_indet_int`, `copyCells_indet_uchar`: a memberwise copy of an indeterminate `int` member is undefined, of an
  unsigned char member carries it (MODEL.md 9.1's S72 [I], CWG2264).
- `resultVal_unset`: a constant expression's result holding a carried value is not a constant expression
  ([expr.const.const]/4). -/

namespace Cxx.Elab

theorem ucharLike_uchar (tg : Target) : ucharLike tg (.basic .uchar) = true := rfl

theorem ucharLike_char_signed (tg : Target) (h : tg.charSigned = true) : ucharLike tg (.basic .char) = false := by
  simp [ucharLike, h]

theorem ucharLike_int (tg : Target) : ucharLike tg (.basic .int) = false := rfl

/-- Where the type is not an unsigned ordinary character type, `carryIf` leaves the expression as it was. -/
theorem carryIf_not (tg : Target) (ty : Ty) (e : TExpr) (h : ucharLike tg ty = false) : carryIf tg ty e = e := by
  simp [carryIf, h]

/-- A value converted from another type is not carried ([basic.indet]/2: it is not of an unsigned ordinary character type). -/
theorem carry_intConv (b : Basic) (e : TExpr) : carry (.intConv b e) = .intConv b e := rfl

/-- A discarded-value expression of another type is S71's. -/
theorem discard_not (tg : Target) (r : R) (h : ucharLike tg r.ty = false) :
    discard tg r = (match r.ty, r.cat with
      | .classT _, .prvalue => tempOf r.const r.ty r.e
      | _, _ => r.e) := by
  unfold discard
  split <;> simp_all [carryIf]

end Cxx.Elab

namespace Cxx

theorem kids_ucharValue (a : TExpr) : (TExpr.ucharValue a).kids = [a] := rfl

theorem seq_ucharValue (o : Seq) (f : Nat) (a : TExpr) :
    Sequencing.expr o (f + 1) (TExpr.ucharValue a) = TExpr.ucharValue (Sequencing.expr o f a) := by
  simp [Sequencing.expr]

theorem numberExt_ucharValue (own : Bool) (f n : Nat) (a : TExpr) :
    TExpr.numberExt own (f + 1) n (.ucharValue a) =
      ((TExpr.numberExt own f n a).1, .ucharValue (TExpr.numberExt own f n a).2) := rfl

end Cxx

namespace Cxx.Eval

theorem carryCell_indet (c : Option (Option Val)) (r : Bool) (conv : Val → Val) :
    carryCell true c r conv = .ok (.unset true) := rfl

theorem carryCell_erroneous (conv : Val → Val) : carryCell false (some none) false conv = .ok (.unset false) := rfl

theorem carryCell_value (v : Val) (r : Bool) (conv : Val → Val) : carryCell false (some (some v)) r conv = .ok (conv v) := rfl

theorem place_unset (cells : Array (Option Val)) (i : Nat) (b : Bool) : place cells i (.unset b) = cells.set! i none := rfl

theorem indetCells_unset_true (i : Nat) : indetCells i (.unset true) = [i] := rfl
theorem indetCells_unset_false (i : Nat) : indetCells i (.unset false) = [] := rfl
theorem indetCells_int (i : Nat) (v : Int) : indetCells i (.int v) = [] := rfl
theorem indetCells_ptr (i : Nat) (p : Ptr) : indetCells i (.ptr p) = [] := rfl

/-- The marks `storeVal` leaves for an indeterminate value stored at cell `i`: `i` is marked. -/
theorem stored_indet (indet : List Nat) (i : Nat) :
    ((indet.filter fun j => !(i ≤ j && j < i + 1)) ++ indetCells i (.unset true)).contains i = true := by
  simp [indetCells]

/-- And for an erroneous one: `i` is not. -/
theorem stored_erroneous (indet : List Nat) (i : Nat) :
    ((indet.filter fun j => !(i ≤ j && j < i + 1)) ++ indetCells i (.unset false)).contains i = false := by
  simp [indetCells]

/-- The cell a carried value is stored in has no value. -/
theorem stored_cell (cells : Array (Option Val)) (i : Nat) (b : Bool) (h : i < cells.size) :
    (place cells i (.unset b))[i]? = some none := by
  simp [place, h]

/-- Store then marked read: an indeterminate value comes back indeterminate. -/
theorem roundtrip_indet (indet : List Nat) (cells : Array (Option Val)) (i : Nat) (r : Bool) (conv : Val → Val) :
    carryCell (((indet.filter fun j => !(i ≤ j && j < i + 1)) ++ indetCells i (.unset true)).contains i)
      (place cells i (.unset true))[i]? r conv = .ok (.unset true) := by
  rw [stored_indet]; rfl

/-- And an erroneous value erroneous. -/
theorem roundtrip_erroneous (indet : List Nat) (cells : Array (Option Val)) (i : Nat) (conv : Val → Val)
    (h : i < cells.size) :
    carryCell (((indet.filter fun j => !(i ≤ j && j < i + 1)) ++ indetCells i (.unset false)).contains i)
      (place cells i (.unset false))[i]? false conv = .ok (.unset false) := by
  rw [stored_erroneous, stored_cell cells i false h]; rfl

theorem asInt_unset (b : Bool) : asInt (.unset b) = unsetStop b := rfl

theorem unsetStop_indet {α : Type} :
    (unsetStop true : M α) = ub "[basic.indet]/2" "use of an indeterminate value of unsigned char type other than to initialize or assign an object of that type, as the second or third operand of a conditional, the right operand of a comma, the operand of a cast to that type or a discarded-value expression" := rfl

theorem unsetStop_erroneous {α : Type} :
    (unsetStop false : M α) = stop (.erroneous "use of an erroneous value of unsigned char type [basic.indet]/2") := rfl

/-- An unmarked call's value that is not carried is passed on as it is. -/
theorem noUnset_int (v : Int) : noUnset (.int v) = pure (.int v) := rfl

theorem indetUCharRead_undefined : ∃ m, indetUCharRead = .undefined m := ⟨_, rfl⟩

/-- The memberwise copy of an `int` member with an indeterminate value is undefined. -/
theorem copyCells_indet_int (tg : Target) (cells : Array (Option Val)) (indet : List Nat) (i k : Nat)
    (ts : List (Ty × Bool)) (acc : List (Option Val)) (h : indet.contains (i + k) = true) :
    ∃ m, copyCells tg cells indet i ((.basic .int, false) :: ts) k acc = .error (.undefined m) :=
  ⟨_, by have h' : i + k ∈ indet := by simpa using h
         simp [copyCells, h', Elab.ucharLike]; rfl⟩

/-- That of an unsigned char member carries it. -/
theorem copyCells_indet_uchar (tg : Target) (cells : Array (Option Val)) (indet : List Nat) (i k : Nat)
    (ts : List (Ty × Bool)) (acc : List (Option Val)) (h : indet.contains (i + k) = true) :
    copyCells tg cells indet i ((.basic .uchar, false) :: ts) k acc =
      copyCells tg cells indet i ts (k + 1) (some (.unset true) :: acc) := by
  have h' : i + k ∈ indet := by simpa using h
  rw [copyCells]; simp [h', Elab.ucharLike]

theorem resultVal_unset (s : State) (b : Bool) : resultVal s (.unset b) = .error .erroneousResult := rfl

end Cxx.Eval
