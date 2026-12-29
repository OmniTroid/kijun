import Cxx.Eval.Const
import Cxx.Sema.Sequencing
/-! [basic.start.term]/3 for objects with static storage duration not usable in constant expressions (S58; [expr.const.defns]/3,
[expr.const.core]/2, /9; MODEL.md 9.2's S58 [D]s; `Env.termTables`, `ConstQuery.ofProgram` in `Cxx/Sema/Elab.lean`). The cheap
properties:

- `ofProgram_callWhy`, `ofProgram_notUsable`, `ofProgram_consts`, `ofProgram_limits`: the query the machine builds at
  termination from the program's tables (`ConstQuery.ofProgram`) gives what semantic analysis's query gives at the end of
  translation: `Env.constCallWhy` on every function of the table of functions, virtual or not, `Env.notUsable` on every
  variable, `Env.consts`, and the policy's limits; `program_tables` and `ofProgram_program`: the sequencing step, which
  `translateWithLog` applies after `Elab.finish`, keeps the tables, so the executed program's query is the same. -/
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

end Cxx
