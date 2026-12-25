import Cxx.Syntax.Parser
import Cxx.Sema.Elab
import Cxx.Sema.Sequencing
/-! Phase 7 ([lex.phases]/1) one declaration at a time: the parser hands each top-level
declaration to semantic analysis as soon as it is parsed, a class once the complete-class contexts
of it and of its nested classes are parsed ([class.mem.general]/7), so each is analyzed before
the next is parsed; then the translation unit is checked as a whole (DESIGN.md, component 3), and
the orders of evaluation the draft leaves open are decided by the policy.
Mirrored by `lang::translate` in `src/lang/sema.cpp`. -/
namespace Cxx

/-- The program, and the lookup state at the end of the translation unit, whose log holds every
declaration (`Sema/Lookup.lean`). -/
def translateWithLog (t : Target) (dialect : Dialect) (ts : List Lex.Token) (policy : Policy := {}) :
    Except String (Program × Lookup.State) := do
  let ((env, prog), st) ← Parse.topLevel (fun (env, prog) d st => Elab.elabDecl env prog d st.log) {} (ts.length + 1)
    (Elab.start t dialect policy) 0 ts
  -- the orders the draft leaves open, decided by the policy (`Sequencing.lean`)
  pure (Sequencing.program policy (← Elab.finish env prog), st)

def translate (t : Target) (dialect : Dialect) (ts : List Lex.Token) (policy : Policy := {}) :
    Except String Program :=
  (translateWithLog t dialect ts policy).map (·.1)

end Cxx
