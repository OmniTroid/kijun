import Cxx.Eval.Const
import Cxx.Sema.Sequencing
/-! [basic.start.term]/3 for objects with static storage duration not usable in constant expressions (S58; [expr.const.defns]/3,
[expr.const.core]/2, /9; MODEL.md 9.2's S58 [D]s; `Env.termTables`, `ConstQuery.ofProgram` in `Cxx/Sema/Elab.lean`). The cheap
properties:

- `ofProgram_callWhy`, `ofProgram_notUsable`, `ofProgram_consts`, `ofProgram_limits`: the query the machine builds at
  termination from the program's tables (`ConstQuery.ofProgram`) gives what semantic analysis's query gives at the end of
  translation: `Env.constCallWhy` on every function of the table of functions, virtual or not, `Env.notUsable` on every
  variable, `Env.consts`, and the policy's limits; `program_tables` and `ofProgram_program`: the sequencing step, which
  `translateWithLog` applies after `Elab.finish`, keeps the tables, so the executed program's query is the same.
- `termOrder_nil`, `termFound_nil`: with no candidate (`termCandidates`: no constructed object with static storage duration
  outside `Program.constDestruction` whose destruction is not trivial and invokes no function that is not constexpr) none is
  found, and the termination pass destroys in S57's order (those not in `Program.constDestruction` in /4's, then those).
- `termCell_int`, `termCell_none`, `termCell_memPtr`, `termCell_dyn`, `termCell_ptr`: the copy of a cell that is no pointer
  value is the cell; a pointer value keeps its path, element and bound, its allocation mapped.
- `termTarget_self`, `termTarget_global`, `termTarget_temp`: a pointer into the object itself is one into its copy; one into
  a variable with static storage duration, or into a temporary a reference extends to it, is one into the outside object of
  its `Obj` (`termOutside`).
- `termOutside_known`: where constant evaluation knows the object's type, the outside object is `outsideVar`'s, usable or
  not by the end of translation's tables.
- `termCandidates_user`, `termCandidates_trivial`, `termCandidates_last`: an object whose destruction invokes a function that
  is not constexpr (`Consts.userDtors`), one whose destruction is trivial, and one of `Program.constDestruction` are no
  candidates, so they are destroyed as before S58. -/
namespace Cxx

namespace Elab

theorem ofProgram_callWhy (env : Env) (prog : Program) (t : Target) (f : Lookup.FunId) (virt : Bool)
    (h : f.val < env.fns.size) :
    (ConstQuery.ofProgram t (env.termTables prog)).callWhy f virt = env.constCallWhy f virt := by
  cases f with
  | mk v =>
    simp only [ConstQuery.ofProgram, Env.termTables, List.getElem?_map, List.getElem?_range h, Option.map_some]
    cases virt <;> rfl

theorem ofProgram_notUsable (env : Env) (prog : Program) (t : Target) (id : Lookup.VarId) :
    (ConstQuery.ofProgram t (env.termTables prog)).notUsable id = env.notUsable id := by
  simp only [ConstQuery.ofProgram, Env.termTables, Env.notUsable]

theorem ofProgram_consts (env : Env) (prog : Program) (t : Target) :
    (ConstQuery.ofProgram t (env.termTables prog)).consts = env.consts := rfl

theorem ofProgram_limits (env : Env) (prog : Program) (t : Target) :
    (ConstQuery.ofProgram t (env.termTables prog)).depth = env.policy.constexprDepth ∧
    (ConstQuery.ofProgram t (env.termTables prog)).steps = env.policy.constexprSteps := ⟨rfl, rfl⟩

end Elab

namespace Sequencing

theorem program_tables (p : Policy) (prog : Program) :
    (program p prog).consts = prog.consts ∧ (program p prog).callWhys = prog.callWhys ∧
    (program p prog).potential = prog.potential ∧ (program p prog).constexprDepth = prog.constexprDepth ∧
    (program p prog).constexprSteps = prog.constexprSteps := ⟨rfl, rfl, rfl, rfl, rfl⟩

/-- The executed program's query at termination is the query of the program `Elab.finish` gave, on the executed program. -/
theorem ofProgram_program (p : Policy) (prog : Program) (t : Target) :
    Elab.ConstQuery.ofProgram t (program p prog) =
      { Elab.ConstQuery.ofProgram t prog with prog := program p prog } := rfl

end Sequencing

namespace Eval

theorem termOrder_nil (cs : List Nat) (cd : Nat → Bool) (u : Nat → Bool) :
    termOrder cs cd [] u = cs.filter (fun a => !cd a) ++ cs.filter cd := by
  simp [termOrder]

theorem termFound_nil (prog : Program) (q : Elab.ConstQuery) (st : State) (h : termCandidates prog st = []) :
    termFound prog q st = pure [] := by
  simp [termFound, h]

theorem termCell_int (f : Nat → Nat) (v : Int) : termCell f (some (.int v)) = some (.int v) := rfl
theorem termCell_none (f : Nat → Nat) : termCell f none = none := rfl
theorem termCell_memPtr (f : Nat → Nat) (m : Option MemPtrV) : termCell f (some (.memPtr m)) = some (.memPtr m) := rfl
theorem termCell_dyn (f : Nat → Nat) (c : Lookup.ClassId) (ph : DynPhase) (p q : List Nat) :
    termCell f (some (.dyn c ph p q)) = some (.dyn c ph p q) := rfl
theorem termCell_ptr (f : Nat → Nat) (a i n : Nat) (path : List Nat) :
    termCell f (some (.ptr (.elem a path i n))) = some (.ptr (.elem (f a) path i n)) := rfl

theorem termTarget_self (prog : Program) (rt : State) (self b : Nat) :
    termTarget prog rt self b self = pure b := by
  simp [termTarget]

theorem termTarget_global (prog : Program) (rt : State) (self b x : Nat) (v : Lookup.VarId) (hx : x ≠ self)
    (h : rt.globals.find? (·.2 == x) = some (.var v, x)) :
    termTarget prog rt self b x = termOutside rt (.var v) x := by
  simp [termTarget, hx, h]

theorem termTarget_temp (prog : Program) (rt : State) (self b x : Nat) (o : Obj) (hx : x ≠ self)
    (hg : rt.globals.find? (·.2 == x) = none) (h : rt.staticTemps.find? (·.2 == x) = some (o, x)) :
    termTarget prog rt self b x = termOutside rt o x := by
  simp [termTarget, hx, hg, h]

theorem termOutside_known (rt : State) (o : Obj) (x : Nat) (s : State) (cm : ConstMode) (hcm : s.cmode = some cm)
    (hk : ((cm.consts.vals.lookup o).isSome || (cm.consts.types.lookup o).isSome) = true) :
    termOutside rt o x s = (do pure (← outsideVar o true).alloc : M Nat) s := by
  simp only [termOutside] at *
  simp [bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, hcm, hk, pure, EStateM.pure]

theorem termCandidates_user (prog : Program) (st : State) (a : Nat) (o : Obj) (al : Alloc)
    (ha : st.allocs[a]? = some al) (hu : destroysUser prog.consts al.ty = true) :
    (a, o) ∉ termCandidates prog st := by
  simp only [termCandidates, List.mem_filterMap, not_exists, not_and]
  intro b _ hb
  split at hb
  · cases hb
  · split at hb
    · rename_i al' o' hal _
      split at hb
      · rename_i hc
        cases hb
        rw [ha] at hal
        cases hal
        simp [hu] at hc
      · cases hb
    · cases hb

theorem termCandidates_trivial (prog : Program) (st : State) (a : Nat) (o : Obj) (al : Alloc)
    (ha : st.allocs[a]? = some al) (ht : needsDtor prog al.ty = false) :
    (a, o) ∉ termCandidates prog st := by
  simp only [termCandidates, List.mem_filterMap, not_exists, not_and]
  intro b _ hb
  split at hb
  · cases hb
  · split at hb
    · rename_i al' o' hal _
      split at hb
      · rename_i hc
        cases hb
        rw [ha] at hal
        cases hal
        simp [ht] at hc
      · cases hb
    · cases hb

theorem termCandidates_last (prog : Program) (st : State) (a : Nat) (o : Obj) (h : destroyedLast prog st a = true) :
    (a, o) ∉ termCandidates prog st := by
  simp only [termCandidates, List.mem_filterMap, not_exists, not_and]
  intro b _ hb
  split at hb
  · cases hb
  · split at hb
    · split at hb
      · cases hb
        contradiction
      · cases hb
    · cases hb

end Eval

end Cxx
