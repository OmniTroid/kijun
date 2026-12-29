import Cxx.Eval.Const
/-! Block variables with static storage duration of reference type and first initialized during termination (S59;
[stmt.dcl]/2, /3, /4, [basic.start.term]/1, /3, /4, [class.temporary]/6, /11, [basic.start.static]/2, [expr.const.init]/4 to /7;
MODEL.md 9.1's S20 and S59 [D]s, 9.2's S59 [I]). The cheap properties:

- `elabVars_static`: a block variable declared `static` that is not an anonymous union, of any type (before S59 one of
  reference type stopped), is elaborated as one of non-reference type was: `elabVar` with static storage duration, a
  `TGlobal` with `block := true` classified where it is declared, and the `.staticInit` statement;
  `elabVars_static_block`: the `TGlobal` it adds is a block variable's.
- `nonVacuous_staticInit`, `nonVacuous_decl`: [stmt.dcl]/2 is about variables with automatic storage duration: a jump may
  pass a block variable with static storage duration (before S59 the reference counted it, a bug).
- `blockTemps_none`: with no block variable with static storage duration, `Env.keepStatics` keeps no temporary.
- `termDecide_none`: outside the termination pass (`Ctx.termEval` unset, as everywhere but `run`'s `termPass`) the completion of
  a block variable's initialization decides nothing more than before S59.
- `termMerge_nil`, `termMerge_zero`: a destruction during which nothing was constructed leaves the worklist as it was, so with
  no block variable first initialized during termination the pass destroys in S58's `termOrder`; fresh objects without constant
  destruction, among others without it, are destroyed first, newest first.
- `termOrder_groups`: S58's `termOrder` is `termGroup`'s groups in turn (0, 1, then 2), each in the reverse order of deemed
  construction, so the worklist starts sorted by group, as `termMerge` keeps it.
- `termCandidates_eq`: S58's candidates are those `termCandidate` (which `termDecide` asks) accepts. -/
namespace Cxx

namespace Elab

theorem elabVars_static (env : Env) (line : Nat) (d : VarDecl) (ds : List VarDecl) (acc : List TStmt) (ev : Nat)
    (ha : d.anon = false) (hs : d.static = true) (hid : d.id = some ev) :
    elabVars env line (d :: ds) acc = (do
      let (env, id, ty, _, inits) ← elabVar (env.addLocal d.name (.var ev)) d true (.local ⟨ev⟩)
      let g : TGlobal ← env.classify ({ id := .var id, ty := ty, inits := inits, line := line, block := true } : TGlobal)
      elabVars { env with staticGlobals := g :: env.staticGlobals } line ds (.staticInit line (.var id) :: acc)) := by
  rw [elabVars]
  simp [ha, hs, hid]

theorem nonVacuous_staticInit (l : Nat) (o : Obj) : (TStmt.staticInit l o).nonVacuous = false := rfl

theorem nonVacuous_decl (l : Nat) (o : Obj) (ty : Ty) (zero : Bool) (inits : Inits) :
    (TStmt.decl l o ty zero inits).nonVacuous = (zero || !inits.isEmpty) := rfl

theorem blockTemps_none (env : Env) (h : env.staticGlobals.all (fun g => !g.block)) : env.blockTemps = [] := by
  simp only [Env.blockTemps, List.flatMap_eq_nil_iff]
  intro g hg
  have := List.all_eq_true.mp h g hg
  simp at this
  simp [this]

end Elab

namespace Eval

theorem termDecide_none (c : Ctx) (xs : List Nat) (h : c.termEval = none) : termDecide c xs = pure () := by
  simp [termDecide, h]

theorem termMerge_nil (rest : List (Nat × Nat)) : termMerge [] rest = rest := rfl

theorem termMerge_zero (fresh rest : List (Nat × Nat)) (hf : ∀ x ∈ fresh, x.2 = 0) (hr : ∀ x ∈ rest, x.2 = 0) :
    termMerge fresh rest = fresh ++ rest := by
  unfold termMerge
  split
  · rename_i h
    simp at h
    simp [h]
  · have f0 : fresh.filter (·.2 == 0) = fresh := List.filter_eq_self.mpr (by intro x hx; simp [hf x hx])
    have r0 : rest.filter (·.2 == 0) = rest := List.filter_eq_self.mpr (by intro x hx; simp [hr x hx])
    have f1 : fresh.filter (·.2 == 1) = [] := List.filter_eq_nil_iff.mpr (by intro x hx; simp [hf x hx])
    have r1 : rest.filter (·.2 == 1) = [] := List.filter_eq_nil_iff.mpr (by intro x hx; simp [hr x hx])
    have f2 : fresh.filter (fun x => decide (x.2 ≥ 2)) = [] := List.filter_eq_nil_iff.mpr (by intro x hx; simp [hf x hx])
    have r2 : rest.filter (fun x => decide (x.2 ≥ 2)) = [] := List.filter_eq_nil_iff.mpr (by intro x hx; simp [hr x hx])
    simp only [f0, r0, f1, r1, f2, r2, List.append_nil]

theorem termOrder_groups (prog : Program) (q : Elab.ConstQuery) (st : State) (cs : List Nat)
    (h : ∀ a ∈ st.termFoundL, destroyedLast prog st a = false) :
    termOrder cs (destroyedLast prog st) st.termFoundL (fun a => (termObj st a).any (termUsable q)) =
      cs.filter (termGroup prog q st · == 0) ++ cs.filter (termGroup prog q st · == 1) ++
        cs.filter (fun a => decide (termGroup prog q st a ≥ 2)) := by
  unfold termOrder
  congr 1
  congr 1
  all_goals apply List.filter_congr
  all_goals intro a _
  all_goals unfold termGroup
  all_goals by_cases hd : destroyedLast prog st a <;> by_cases hf : st.termFoundL.contains a <;>
    by_cases hu : (termObj st a).any (termUsable q) <;> simp_all
  all_goals have := h a (List.contains_iff_mem.mp hf)
  all_goals simp_all

theorem termCandidates_eq (prog : Program) (st : State) :
    termCandidates prog st = st.constructed.filterMap fun a => (termCandidate prog st a).map (a, ·) := by
  unfold termCandidates termCandidate
  congr 1
  funext a
  split
  · rfl
  · split <;> (try split) <;> rfl

end Eval

end Cxx
