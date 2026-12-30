import Cxx.Eval.Const
import Cxx.Syntax.Parser
/-! Placement new-expressions with the implementation's <new> (S62; [expr.new], [new.delete.placement], [intro.object]/2,
[basic.life]/2, /9 to /12, [basic.indet]/1, [class.union.general]/6, [expr.const.core]/2; MODEL.md's destructor and union
sections, 9.1, 9.2 and 14). The cheap properties:

- `unary_new`, `unary_global_new`: the parser's new branch of `unary` is taken at the keyword `new`, after `::` or not
  (`newExpr`); `unary_keyword_other`: at any other keyword the old dispatch on the keyword is unchanged (restated in S63 for
  the keywords other than `delete`, whose branch `Formal/NewDelete.lean`'s `unary_delete` states).
- `placementParams_eq`: the one allocation function a placement new-expression of the subset may select has the
  parameter-type-list `(std::size_t, void*)`, `std::size_t` the target's `unsigned long`.
- `whyNot_placementNew`: constant evaluation leaves a placement new-expression to the machine's constant mode
  (`NotConstant.machine`), where [expr.const.core]/2's new-expression bullet is decided (`NotConstant.placementNew`).
- `vacantAlong_nil`, `indet_nil`: an allocation without entries of `Alloc.vacant` and `Alloc.indet`, every allocation of a
  program without a placement new-expression, gives the new checks nothing to report (the messages of `checkEnded` and
  `checkDestroyEnded`, the reads of `readAt` and `readUChar` as before), and `stateOf_new` that the construction states are
  read as before whatever they hold.
- `clearRange_outside`: `reuseAt`'s clearing of the new object's cells leaves every cell outside them as it was, and
  `filterBelow_keeps` that its filters keep every entry of the construction states, ends of lifetimes and vacant places that is
  not at or below the new object. -/
namespace Cxx

namespace Parse
open Cxx.Lex (Token Tok)

theorem unary_new (st : Lookup.State) (fuel : Nat) (k : Nat) (o : PP.Origin) (rest : List Token) :
    unary st (fuel + 1) ({ tok := .keyword "new", line := k, origin := o } :: rest) = newExpr st fuel false rest := by
  simp [unary]

theorem unary_global_new (st : Lookup.State) (fuel : Nat) (k k' : Nat) (o o' : PP.Origin) (rest : List Token) :
    unary st (fuel + 1) ({ tok := .punct "::", line := k, origin := o } :: { tok := .keyword "new", line := k', origin := o' } :: rest) =
      newExpr st fuel true rest := by
  simp [unary]

/-- At a keyword other than `new`, `delete` (S63), `sizeof`, `alignof` and `throw`, `unary` takes the arm S61's took: the
noexcept operator's stop, the stop of `co_await` and `co_yield`, or a postfix-expression. -/
theorem unary_keyword_other (st : Lookup.State) (fuel : Nat) (kw : String) (k : Nat) (o : PP.Origin) (rest : List Token)
    (h : kw ≠ "new") (h1 : kw ≠ "sizeof") (h2 : kw ≠ "alignof") (h3 : kw ≠ "throw") (h4 : kw ≠ "delete") :
    unary st (fuel + 1) ({ tok := .keyword kw, line := k, origin := o } :: rest) =
      (if kw == "noexcept" then fail ({ tok := .keyword kw, line := k, origin := o } :: rest) "the noexcept operator is not in the reference yet"
       else if ["co_await", "co_yield"].contains kw then
         fail ({ tok := .keyword kw, line := k, origin := o } :: rest) s!"'{kw}' is not in the reference yet"
       else postfixExpr st fuel ({ tok := .keyword kw, line := k, origin := o } :: rest)) := by
  simp_all [unary]

end Parse

namespace Elab

theorem placementParams_eq : placementParams = [.basic .ulong, .ptr false (.basic .void)] := rfl

theorem whyNot_placementNew (t : Target) (L : Layouts) (consts : Consts) (nu : Lookup.VarId → Bool)
    (cw : Lookup.FunId → Bool → NotConstant) (fuel : Nat) (ty : Ty) (c : Bool) (p : TExpr) (z : Bool)
    (inits : List (List Nat × TExpr)) (f : Lookup.FunId) (d : Option Lookup.FunId) :
    whyNot t L consts nu cw (fuel + 1) (.placementNew ty c p z inits f d) = .constexprCall := by
  simp [whyNot]

theorem placementNew_machine : NotConstant.machine .constexprCall = true := rfl

end Elab

namespace Eval

/-- No vacant place: `checkEnded`'s and `checkDestroyEnded`'s new tests never hold, so their messages are S61's. -/
theorem vacantAlong_nil (a : Alloc) (p : List Nat) (h : a.vacant = []) :
    a.vacant.any (·.isPrefixOf p) = false ∧ a.vacant.contains p = false := by
  simp [h]

/-- No cell with an indeterminate value: `readAt`'s and `readUChar`'s new tests never hold, and `storeVal` leaves the list as
it is. -/
theorem indet_nil (a : Alloc) (i n : Nat) (h : a.indet = []) :
    a.indet.contains i = false ∧ a.indet.any (fun j => i ≤ j && j < i + n) = false := by
  simp [h]

/-- The construction states are read as before, whatever `Alloc.vacant`, `Alloc.indet` and `Alloc.constNew` hold. -/
theorem stateOf_new (L : Layouts) (a : Alloc) (v : List (List Nat)) (ix : List Nat) (cn : Bool) (p : List Nat) :
    stateOf L { a with vacant := v, indet := ix, constNew := cn } p = stateOf L a p := by
  have go : ∀ (q pre : List Nat) (st : Option CState),
      stateOf.go L { a with vacant := v, indet := ix, constNew := cn } pre q st = stateOf.go L a pre q st := by
    intro q
    induction q with
    | nil => intro pre st; simp [stateOf.go]
    | cons k rest ih => intro pre st; simp only [stateOf.go]; exact ih _ _
  simp only [stateOf]
  exact go _ _ _

/-- `reuseAt`'s fold over the new object's `n` cells from `i` leaves every other cell as it was. -/
theorem clearRange_outside (cells : Array (Option Val)) (i : Nat) :
    ∀ n k, (k < i ∨ i + n ≤ k) → ((List.range n).foldl (fun cs j => cs.set! (i + j) none) cells)[k]? = cells[k]?
  | 0, _, _ => by simp
  | n + 1, k, h => by
    rw [List.range_succ, List.foldl_append]
    simp only [List.foldl_cons, List.foldl_nil]
    have ih := clearRange_outside cells i n k (by omega)
    have hne : i + n ≠ k := by omega
    simp only [Array.set!]
    rw [Array.getElem?_setIfInBounds_ne hne]
    exact ih

/-- `reuseAt`'s filters keep every entry that is not at or below the new object's path `p`. -/
theorem filterBelow_keeps {α : Type} (xs : List α) (path : α → List Nat) (p : List Nat) (x : α) (hx : x ∈ xs)
    (hp : p.isPrefixOf (path x) = false) : x ∈ xs.filter (fun y => !p.isPrefixOf (path y)) := by
  simp [List.mem_filter, hx, hp]

end Eval

end Cxx
