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
- `blockTemps_none`: with no block variable with static storage duration, `Env.keepStatics` keeps no temporary. -/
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

end Cxx
