import Cxx.Eval.Machine
import Cxx.Syntax.Parser
import Formal.AlignSpec
/-! Conditions that declare variables and the init-statements of selection statements (S79; MODEL.md 2.1, 9.1, 14): the cheap
properties of the parser's choice ([stmt.pre]/7), of semantic analysis's forms and of the machine's loops.

- `declSpecShape_other`, `condDeclFollows_other`, `condDeclFollows_ident`: the shape test of a condition-declaration
  (`condDeclFollows`) is false on a condition that starts with a literal, an operator other than `::` or a name that starts no
  type, so such a condition is an expression ([stmt.ambig]/3: by syntax only).
- `condition_old`: where S78's `condition` (copied as `S78.condition`) gave an expression and the shape test is false, today's
  gives that expression as `Cond.expr`, the state unchanged: every earlier `if`, `while` and `switch` parses as before.
- `initFollows_close`: an `if` or `switch` whose condition is closed by its `)` before any `;` has no init-statement.
- `condValue_expr`: a condition that is an expression is converted to bool as before S79, with no declaration.
- `elabStmt_if_old`, `elabStmt_while_old`: an if or while statement without init-statement or condition-declaration elaborates as
  in S78 (the loop's declaration list empty).
- `elabStmt_if_init`: an if statement with an init-statement elaborates to the block of [stmt.if]/3's equivalence.
- `condDecl_spec`: a condition-declaration is declared as a declaration statement of one variable, counted for [stmt.dcl]/2.
- `nonVacuous_cond`: the declaration of a condition with an initializer is never vacuous.
- `exec_whileS_nil`, `exec_forS_nil`: the machine's loops without a declaration are S78's `loop`.
- `loopDecl_succ`: an iteration of a loop whose condition declares a variable: the declaration's statements, then the condition,
  substatement and expression in their scope, and the destruction of what they made (`destroyAll`) on every way out of the
  iteration, normal or by an exception that unwinds ([stmt.while]/2's note, [stmt.for]/1). -/
namespace Cxx.Parse
open Cxx.Lex (Token Tok)

/-- S78's `condition` (before S79), for `condition_old`. -/
def S78.condition (st : Lookup.State) (initOk : Bool) (ts : List Token) : Except Err (Expr × List Token) :=
  if isKw "alignas" ts then fail ts "a condition that declares a variable is not in the reference yet" else
  match expression st depthLimit ts with
  | .ok (c, rest) =>
    if initOk && isPunct ";" rest then fail rest "an init-statement of a selection statement is not in the reference yet"
    else .ok (c, rest)
  | .error e =>
    if !isNotYet e && startsType st ts then fail ts "a condition that declares a variable is not in the reference yet"
    else .error e

theorem declSpecShape_other (st : Lookup.State) (t : Token) (rest : List Token)
    (hk : ∀ k, t.tok ≠ .keyword k) (hi : ∀ n, t.tok ≠ .ident n) (hc : t.tok ≠ .punct "::") :
    declSpecShape st (t :: rest) = none := by
  rcases t with ⟨tok, l, o⟩
  simp only at hk hi hc
  cases tok with
  | keyword k => exact absurd rfl (hk k)
  | ident n => exact absurd rfl (hi n)
  | punct p =>
    have : p ≠ "::" := fun h => hc (by rw [h])
    simp [declSpecShape, declSpecShape.go, this]
  | _ => simp [declSpecShape, declSpecShape.go]

theorem condDeclFollows_other (st : Lookup.State) (t : Token) (rest : List Token)
    (hk : ∀ k, t.tok ≠ .keyword k) (hi : ∀ n, t.tok ≠ .ident n) (hc : t.tok ≠ .punct "::") :
    condDeclFollows st (t :: rest) = false := by
  have ha : isKw "alignas" (t :: rest) = false := by
    rcases t with ⟨tok, l, o⟩
    cases tok with
    | keyword k => exact absurd rfl (hk k)
    | _ => simp [isKw]
  simp [condDeclFollows, condSpecRest, skipAligns_none _ _ ha, declSpecShape_other st t rest hk hi hc]

theorem condDeclFollows_ident (st : Lookup.State) (n : String) (l : Nat) (o : PP.Origin) (rest : List Token)
    (h : startsType st ({ tok := .ident n, line := l, origin := o } :: rest) = false) :
    condDeclFollows st ({ tok := .ident n, line := l, origin := o } :: rest) = false := by
  have ha : isKw "alignas" ({ tok := .ident n, line := l, origin := o } :: rest) = false := by simp [isKw]
  simp [condDeclFollows, condSpecRest, skipAligns_none _ _ ha, declSpecShape, declSpecShape.go, h]

theorem condition_old (st : Lookup.State) (initOk : Bool) (ts : List Token) (c : Expr) (rest : List Token)
    (hb : ¬ (isPunct "[" ts = true ∧ isPunct "[" (ts.drop 1) = true)) (hd : condDeclFollows st ts = false)
    (h : S78.condition st initOk ts = .ok (c, rest)) :
    condition st ts = .ok (.expr c, st, rest) := by
  unfold S78.condition at h
  by_cases ha : isKw "alignas" ts = true
  · simp [ha, fail] at h
  · simp only [ha] at h
    unfold condition
    have hb' : (isPunct "[" ts && isPunct "[" (ts.drop 1)) = false := by
      cases h1 : isPunct "[" ts <;> cases h2 : isPunct "[" (ts.drop 1) <;> simp_all
    simp only [hb', ha, hd, Bool.false_or, Bool.false_eq_true, ↓reduceIte]
    cases he : expression st depthLimit ts with
    | error e => simp [he] at h; split at h <;> simp [fail] at h <;> exact absurd h (by simp)
    | ok p =>
      rcases p with ⟨c', r'⟩
      simp only [he] at h
      cases hi : (initOk && isPunct ";" r') with
      | true => simp [hi, fail] at h
      | false =>
        simp only [hi, Bool.false_eq_true, ↓reduceIte, Except.ok.injEq, Prod.mk.injEq] at h
        obtain ⟨rfl, rfl⟩ := h; rfl

theorem initFollows_close (l : Nat) (o : PP.Origin) (rest : List Token) :
    initFollows 0 ({ tok := .punct ")", line := l, origin := o } :: rest) = false := by
  simp [initFollows]

end Cxx.Parse

namespace Cxx.Elab

theorem condValue_expr (env : Env) (e : Expr) :
    env.condValue (.expr e) = (do pure (env, [], ← toBool env (← elabExpr 100000 env e))) := rfl

theorem condDecl_spec (env : Env) (line : Nat) (d : VarDecl) :
    env.condDecl line d = (do
      let (env, ss) ← elabVars { env with line := line } line [d] []
      pure ({ env with initSinceSwitch := env.initSinceSwitch + (ss.filter TStmt.nonVacuous).length },
            match ss with | [s] => s | ss => .group ss)) := rfl

theorem nonVacuous_cond (l : Nat) (o : Obj) (ty : Ty) (zero : Bool) (i : List Nat × TExpr) (is : List (List Nat × TExpr)) :
    (TStmt.decl l o ty zero (i :: is)).nonVacuous = true := by
  simp [TStmt.nonVacuous]

end Cxx.Elab

namespace Cxx.Eval

theorem exec_whileS_nil (fuel : Nat) (c : Ctx) (cnd : TExpr) (body : TStmt) (s : State) (h : s.seek = none) :
    exec (fuel + 1) c (.whileS [] cnd body) s = loop fuel c (some cnd) none body true s := by
  rw [exec]
  simp [bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, h]

theorem exec_forS_nil (fuel : Nat) (c : Ctx) (cnd it : Option TExpr) (body : TStmt) (s : State) (h : s.seek = none) :
    exec (fuel + 1) c (.forS none [] cnd it body) s = loop fuel c cnd it body true s := by
  rw [exec]
  simp [bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, h]

theorem loopDecl_succ (fuel : Nat) (c : Ctx) (ds : List TStmt) (cnd : TExpr) (it : Option TExpr) (body : TStmt) :
    loopDecl (fuel + 1) c ds cnd it body = (do
      tick
      let (_, c', made) ← execSeq fuel c ds []
      let r ← attempt (do
        let cv ← fullExprD fuel c' (do asInt (← evalR fuel c' cnd))
        if cv == 0 then pure (some Flow.normal)
        else
          match ← exec fuel c' body with
          | .brk => pure (some Flow.normal)
          | .ret v => pure (some (Flow.ret v))
          | _ => do
            match it with
            | some e => fullExprD fuel c' (evalDiscard fuel c' e)
            | none => pure ()
            pure none : M (Option Flow))
      match r with
      | .error x => do
        if unwinds c.depth x then destroyAll fuel c made
        throw x
      | .ok res => do
        destroyAll fuel c made
        match res with
        | some f => pure f
        | none => loopDecl fuel c ds cnd it body) := by
  rw [loopDecl]; rfl

end Cxx.Eval

namespace Cxx.Elab

theorem elabStmt_if_old (fuel : Nat) (env : Env) (line : Nat) (c : Expr) (th : Stmt) (el : Option Stmt) :
    elabStmt (fuel + 1) env (.ifS line none (.expr c) th el) = (do
      let env := { env with line := line }
      let cc ← toBool env (← elabExpr 100000 env c)
      let (e1, thenS) ← elabStmt fuel { env with depth := env.depth + 1 } th
      let env := (env.after e1)
      match el with
      | some el => do
        let (e2, te) ← elabStmt fuel { env with depth := env.depth + 1 } el
        pure ((env.after e2), .ifS cc thenS (some te))
      | none => pure (env, .ifS cc thenS none)) := by
  rfl

theorem elabStmt_while_old (fuel : Nat) (env : Env) (line : Nat) (c : Expr) (b : Stmt) :
    elabStmt (fuel + 1) env (.whileS line (.expr c) b) = (do
      let env := { env with line := line }
      let cc ← toBool env (← elabExpr 100000 env c)
      let (e1, tb) ← elabStmt fuel { env with depth := env.depth + 1, loops := env.loops + 1, breakable := env.breakable + 1 } b
      pure ((env.after e1), .whileS [] cc tb)) := by
  rfl

/-- [stmt.if]/3: an if statement with an init-statement elaborates to the block of the equivalence, `{ init-statement if
(condition) ... }`, the condition's declaration before the if statement in it, the substatements in guarded scopes
([basic.scope.block]/2). -/
theorem elabStmt_if_init (fuel : Nat) (env : Env) (line : Nat) (i : Stmt) (c : Cond) (th : Stmt) (el : Option Stmt) :
    elabStmt (fuel + 1) env (.ifS line (some i) c th el) = (do
      let env := { env with line := line }
      let inner := { env with depth := env.depth + 1, guardMsg := condGuardMsg }
      let (inner, t) ← elabStmt fuel inner i
      let (inner, td, cc) ← inner.condValue c
      let body := { inner with depth := inner.depth + 1, guarded := some (inner.depth + 1) }
      let (e1, thenS) ← match th with
        | .block ss => do
          let (e1, ts) ← elabBlock fuel body ss []
          pure (e1, TStmt.block ts)
        | th => elabStmt fuel body th
      let inner := inner.after e1
      let body := { inner with depth := inner.depth + 1, guarded := some (inner.depth + 1) }
      match el with
      | some el => do
        let (e2, te) ← match el with
          | .block ss => do
            let (e2, ts) ← elabBlock fuel body ss []
            pure (e2, TStmt.block ts)
          | el => elabStmt fuel body el
        pure (env.after e2, .block ([t] ++ td ++ [.ifS cc thenS (some te)]))
      | none => pure (env.after inner, .block ([t] ++ td ++ [.ifS cc thenS none]))) := by
  rfl

end Cxx.Elab
