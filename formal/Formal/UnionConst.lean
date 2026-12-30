import Cxx.Eval.Const
import Formal.BitConst
/-! The active members of unions in constant evaluation (S57; [intro.object]/11, /12, [class.union.general]/2, /5,
[expr.const.core]/2, [expr.const.const]/4, [dcl.init.general]/5; MODEL.md 9.2's S57 [D]s; `CVal.unionRec`, `unionActive`,
`unionMarks`, `zeroMark`, `Consts.copyOf`, `constCell`, `cellWhy`, `unionFold`, `Env.foldLits` in `Cxx/Sema/Elab.lean`,
`objVals` in `Cxx/Eval/Const.lean`). The cheap properties:

- `unionActive_record`, `unionActive_below`, `unionActive_nil`: the record of a union's active member at its own path, the
  last entry, decides it; a write below it, the last entry, through member `k` makes `k` active; with no entry the first
  member is (zero-initialization). `unionActive_old` (`Formal/BitConst.lean`) gives S41's rule wherever there is no
  record, so `constCell_old` holds for values without records on the way.
- `unionMarks_nil`, `zeroMark_nil`: an initialization through no union, or of an object that is no union, records nothing,
  so for an object without unions `constVals` and `tempValsL` give the writes they gave before S57.
- `constCell_inactive`, `cellWhy_inactive`: a read through a union whose record names another member or none has no
  value, and its rule is [expr.const.core]/2's non-active member (`NotConstant.inactive`).
- `copyOf_noUnion`: a copy of a subobject reached through no union is S56's (`S56.copyOf`, copied), the union check only
  refusing copies through a non-active member.
- `objVals_inactive`: at the boundary a union without an active member is its record `-1` only ([intro.object]/12: no
  constituent values).
- `unionFold_none`, `unionFold_some`: in the folded form a union's record is `TExpr.endActive`, or the zero-initialization
  of the member it names.
- `foldLits_noUnion`: the folded literals of values none of which is at a union's path are S56's (`S56.foldLits`, copied),
  so with `foldObject_nondyn` (`Formal/ConstDyn.lean`) an object without unions or dynamic subobjects folds as in S55.
- `destroyedLast_noTemp`: the termination pass's objects with constant destruction ([basic.start.term]/3) are S55's for a
  program whose `Program.constDestruction` names no temporary a reference extends with static storage duration. -/
namespace Cxx

namespace Elab

theorem unionActive_record (vals : List (List Nat × CVal)) (pre : List Nat) (m : Option Nat) :
    unionActive ((pre, CVal.unionRec m) :: vals) pre = m := by
  cases m <;> simp [unionActive, CVal.unionRec, CVal.unionMember]

theorem unionActive_below (vals : List (List Nat × CVal)) (pre rest : List Nat) (k : Nat) (v : CVal) :
    unionActive ((pre ++ k :: rest, v) :: vals) pre = some k := by
  simp [unionActive]
  omega

theorem unionActive_nil (pre : List Nat) : unionActive [] pre = some 0 := rfl

theorem unionMarks_nil (L : Layouts) (ty : Ty) (p : List Nat) (h : L.unionSteps ty [] p = []) : unionMarks L ty p = [] := by
  simp [unionMarks, h]

theorem zeroMark_nil (L : Layouts) (ty : Ty) (p : List Nat) (h : L.isUnionAt ty p = false) : zeroMark L ty p = [] := by
  unfold zeroMark
  unfold Layouts.isUnionAt at h
  split
  · rename_i id hid
    rw [hid] at h
    cases hc : L.cls? id with
    | none => rfl
    | some c => simp [hc] at h; simp [h]
  · rfl

theorem constCell_inactive (L : Layouts) (c : Lookup.ClassId) (cl : ClassLayout) (vals : List (List Nat × CVal))
    (k : Nat) (rest done : List Nat) (hc : L.cls? c = some cl) (hu : cl.isUnion = true)
    (ha : unionActive vals done.reverse ≠ some k) : constCell L (.classT c) vals (k :: rest) done = none := by
  simp [constCell, hc, hu, ha]

theorem cellWhy_inactive (L : Layouts) (c : Lookup.ClassId) (cl : ClassLayout) (vals : List (List Nat × CVal))
    (k : Nat) (rest done : List Nat) (hc : L.cls? c = some cl) (hu : cl.isUnion = true)
    (ha : unionActive vals done.reverse ≠ some k) : cellWhy L (.classT c) vals (k :: rest) done = .inactive := by
  simp [cellWhy, hc, hu, ha]

namespace S56
/-- S56's `Consts.copyOf` (before S57), copied from `e1a4af7`. -/
def copyOf (consts : Consts) (loc : CLoc) : Option (List (List Nat × CVal)) := do
  let vs ← (match loc.root with
    | .obj o _ => (consts.vals.lookup o).map (·.2)
    | .temp _ vals => some (vals.map fun (q, v) => (q, v.val))
    | _ => none)
  let pre := loc.path
  some (vs.reverse.filterMap fun (q, v) => if pre.isPrefixOf q then some (q.drop pre.length, v) else none)

/-- S56's `Env.foldLits` (before S57), copied from `e1a4af7`. -/
def foldLits (env : Env) (c : Lookup.ClassId) (vals : List (List Nat × CVal)) : Except NotConstant (List (List Nat × TExpr)) :=
  vals.mapM fun (q, v) => match (cellTy env.layouts (.classT c) q).bind (env.litOfVal · v) with
    | some x => .ok (q, x)
    | none => .error (.notYet "a value of a scalar of an object of class type that the folded initialization does not write")
end S56

/-- (S65: for a subobject with scalars, where S65's copy of an object without scalars does not apply.) -/
theorem copyOf_noUnion (consts : Consts) (L : Layouts) (loc : CLoc)
    (h : ∀ rt, consts.rootTy loc.root = some rt → L.unionSteps rt [] loc.path = [])
    (hc : ∀ rt, consts.rootTy loc.root = some rt → L.cellCount (L.typeAt rt loc.path) ≠ 0) :
    consts.copyOf L loc = S56.copyOf consts loc := by
  obtain ⟨root, path⟩ := loc
  cases root with
  | obj o g =>
    cases hv : consts.vals.lookup o with
    | none => simpa [Consts.copyOf, S56.copyOf, hv] using hc
    | some x =>
      obtain ⟨rt, vs⟩ := x
      have hs := h rt (by simp [Consts.rootTy, hv])
      have hc' := hc rt (by simp [Consts.rootTy, hv])
      simp [Consts.copyOf, S56.copyOf, hv, hs, Consts.rootTy, hc']
  | temp ty vals =>
    have hs := h ty (by simp [Consts.rootTy])
    have hc' := hc ty (by simp [Consts.rootTy])
    simp [Consts.copyOf, S56.copyOf, hs, Consts.rootTy, hc']
  | str b us ev =>
    have hc' := hc (.array true (.basic b) us.length) (by simp [Consts.rootTy])
    simp [Consts.copyOf, S56.copyOf, Consts.rootTy, hc']
  | typeInfo _ => simp [Consts.copyOf, S56.copyOf, Consts.rootTy]

theorem unionFold_none (L : Layouts) (ty : Ty) (q : List Nat) :
    unionFold L ty q (CVal.unionRec none) = some [(q, .endActive)] := by
  simp [unionFold, CVal.unionRec, CVal.unionMember]

theorem unionFold_some (L : Layouts) (ty : Ty) (q : List Nat) (k : Nat) (u : Lookup.ClassId) (c : ClassLayout) (mt : Ty)
    (ht : L.typeAt ty q = .classT u) (hc : L.cls? u = some c) (hm : c.members[k]? = some mt) :
    unionFold L ty q (CVal.unionRec (some k)) = some [(q ++ [k], .zero mt)] := by
  have hk : ¬ ((k : Int) < 0) := by omega
  simp [unionFold, CVal.unionRec, CVal.unionMember, ht, hc, hm, hk]

theorem mapM_flatten_single {α β ε : Type} (f : α → Except ε (List β)) (g : α → Except ε β) (l : List α)
    (h : ∀ x ∈ l, f x = (g x).map fun y => [y]) : (l.mapM f).map List.flatten = l.mapM g := by
  induction l with
  | nil => rfl
  | cons a rest ih =>
    have ih' := ih (fun x hx => h x (by simp [hx]))
    simp only [List.mapM_cons, h a (by simp)]
    cases g a with
    | error e => rfl
    | ok y =>
      revert ih'
      cases List.mapM g rest <;> cases List.mapM f rest <;>
        simp [bind, Except.bind, Except.map, pure, Except.pure]

theorem foldLits_noUnion (env : Env) (c : Lookup.ClassId) (vals : List (List Nat × CVal))
    (h : ∀ qv ∈ vals, env.layouts.isUnionAt (.classT c) qv.1 = false) :
    env.foldLits c vals = S56.foldLits env c vals := by
  unfold Env.foldLits S56.foldLits
  apply mapM_flatten_single
  intro qv hqv
  obtain ⟨q, v⟩ := qv
  simp only [h (q, v) hqv]
  cases (cellTy env.layouts (.classT c) q).bind (env.litOfVal · v) <;> rfl

end Elab

namespace Eval
open Elab (CVal NotConstant)

/-- S57's termination order: for a program whose `constDestruction` names no temporary a reference extends with static
storage duration, the objects destroyed last are S55's, the variables it names. -/
theorem destroyedLast_noTemp (prog : Program) (st : State) (a : Nat)
    (h : ∀ x ∈ st.staticTemps, x.1 ∉ prog.constDestruction) :
    destroyedLast prog st a = (st.globals.find? (·.2 == a)).any (fun (id, _) => prog.constDestruction.contains id) := by
  unfold destroyedLast
  cases hf : st.staticTemps.find? (·.2 == a) with
  | none => simp
  | some x =>
    have hm := List.mem_of_find?_eq_some hf
    have hx := h x hm
    simp [hx]

theorem objVals_inactive (L : Layouts) (cells : Array (Option Val)) (fuel : Nat) (nv : Bool) (id : Lookup.ClassId)
    (c : ClassLayout) (off : Nat) (path : List Nat) (hc : L.cls? id = some c) (hu : c.isUnion = true)
    (hn : cells[off]? = some none) :
    objVals L cells (fuel + 1) nv (.classT id) off path = .ok [(path, .int (-1))] := by
  simp [objVals, hc, hu, hn]

end Eval

end Cxx
