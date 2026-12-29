import Cxx.Syntax.Parser
import Cxx.Sema.Elab
import Cxx.Sema.Sequencing
import Cxx.Eval.Const
/-! Phase 7 ([lex.phases]/1) one declaration at a time: the parser hands each top-level
declaration to semantic analysis as soon as it is parsed, a class once the complete-class contexts
of it and of its nested classes are parsed ([class.mem.general]/7), so each is analyzed before
the next is parsed; then the translation unit is checked as a whole (DESIGN.md, component 3), and
the orders of evaluation the draft leaves open are decided by the policy.
Mirrored by `lang::translate` in `src/lang/sema.cpp`. -/
namespace Cxx

/-- The program, and the lookup state at the end of the translation unit, whose log holds every
declaration (`Sema/Lookup.lean`). -/
def translateWithLog (t : Target) (dialect : Dialect) (ts : List Lex.Token) (policy : Policy := {})
    (lib : List Lex.Token := []) : Except String (Program × Lookup.State) := do
  let emit := fun (env, prog) d st => Elab.elabDecl env prog d st
  -- the machine's constant mode, which semantic analysis reaches through its hook (S52, DESIGN.md component 7), on the
  -- snapshot with the policy's points of destruction of parameters (S55, `Sequencing.withParamEnds`)
  let (env0, prog0) := Elab.start t dialect policy
  let env0 : Elab.Env := { env0 with
    constHook := fun q => Eval.constEvalCall (Sequencing.withParamEnds policy q)
    constObjHook := fun q => Eval.constEvalObj (Sequencing.withParamEnds policy q)
    constDtorHook := fun q => Eval.constEvalDestroy (Sequencing.withParamEnds policy q) }
  let ((env, prog), st) ← Parse.topLevel emit {} (ts.length + 1) (env0, prog0) [] ts
  -- [expr.dynamic.cast]/10: a failed cast to a reference type throws a std::bad_cast, whose definition
  -- is the library's (component 12). If the unit has such a cast and has not included <typeinfo>, the
  -- implementation's <typeinfo>, preprocessed on its own (`lib`, a unit of the library), is added after
  -- the unit's last declaration: its namespace and class get the keys, so the IDs, a later #include
  -- would give them ([basic.link]/8), and no lookup of the program sees them, every point being earlier
  -- (MODEL.md 14)
  let ((env, prog), st) ←
    if Elab.needsBadCast env prog && env.badCastClass.isNone then
      match Parse.topLevel emit st (lib.length + 1) (env, prog) [] lib with
      | .ok r => pure r
      | .error e => .error s!"the implementation's <typeinfo>, added to the translation unit for the std::bad_cast a dynamic_cast to a reference type throws, is not in the reference yet with this program: {e}"
    else pure ((env, prog), st)
  -- the orders the draft leaves open, decided by the policy (`Sequencing.lean`)
  pure (Sequencing.program policy (← Elab.finish env prog), st)

def translate (t : Target) (dialect : Dialect) (ts : List Lex.Token) (policy : Policy := {})
    (lib : List Lex.Token := []) : Except String Program :=
  (translateWithLog t dialect ts policy lib).map (·.1)

end Cxx
