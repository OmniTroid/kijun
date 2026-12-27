import Cxx.Sema.Elab
/-! The names of the `type_info` objects of local classes and enumerations and of unnamed member classes and
enumerations (MODEL.md 14, S37; `Mangle` in `Cxx/Sema/Mangle.lean`, `Env.mangleCtx`, `Env.locals`,
`Env.unnamedIndex` in `Cxx/Sema/Elab.lean`).

- `localFn_global`, `localFn_ns`, `entName_global`, `entName_ns`, `entName_not_local`: a class or an enumeration whose parent chain reaches
  no function body gets its name without its encoding, so `Ctx.fn` is never asked for it: the names of S34
  are unchanged.
- `mangleCtx_cls_global`, `mangleCtx_cls_ns`, `mangleCtx_cls_member`, `mangleCtx_enm_global`,
  `mangleCtx_enm_ns`, `mangleCtx_enm_member`: a class or an enumeration whose key names a namespace scope
  or a class gets the entity it got before, with no unnamed number, so `unq` is its <source-name>
  (`unq_named`).
- `addLocal_none`, `addLocal_some`: outside a function body nothing is recorded as local; in one, the
  entity is recorded with the function analysis is in.
- `localsNamed_two`, `mangleCtx_cls_local_dup`, `mangleCtx_enm_local_dup`: two distinct local entities of
  one name in one function make the name of either a stop (the discriminator); `mangleCtx_cls_local`: a
  local class that is its function's only local entity of its name is named relative to that function.
- `unnamedIndex_lt`, `unnamedIndex_ne`: distinct unnamed members of one class get distinct numbers, in the
  order of their events.
- `utName_zero`, `utName_one`, `funName_assign`: `Ut_`, `Ut0_`, and `aS` for `operator=`. -/
namespace Cxx
open Cxx.Lookup (ClassId EnumId)

namespace Mangle

theorem localFn_global (C : Ctx) (k : Nat) : localFn C (k + 1) .global = .ok none := rfl

theorem localFn_ns (C : Ctx) (k : Nat) (n : Lookup.NsId) : localFn C (k + 1) (.ns n) = .ok none := rfl

theorem unq_named (n : String) (p : Parent) : unq { name := n, parent := p } = source n := rfl

theorem utName_zero : utName 0 = "Ut_" := rfl

theorem utName_one : utName 1 = "Ut0_" := by decide

theorem funName_assign : funName "operator=" = .ok "aS" := rfl

/-- Without a function body in the parent chain, the name of a class or an enumeration is its unscoped or
nested name: `encoding`, and so `Ctx.fn`, is not used. -/
theorem entName_global (C : Ctx) (fuel : Nat) (key : Key) (n : String) :
    entName C (fuel + 1) key n .global = sub key (pure n) := rfl

theorem entName_ns (C : Ctx) (fuel : Nat) (key : Key) (n : String) (m : Lookup.NsId) :
    entName C (fuel + 1) key n (.ns m) =
      sub key (if C.isStd m then pure ("St" ++ n) else do pure ("N" ++ (← pfx C fuel (.ns m)) ++ n ++ "E")) := rfl

theorem entName_not_local (C : Ctx) (fuel : Nat) (key : Key) (n : String) (k : ClassId)
    (h : localFn C 1000 (.cls k) = .ok none) :
    entName C (fuel + 1) key n (.cls k) = sub key (do pure ("N" ++ (← pfx C fuel (.cls k)) ++ n ++ "E")) := by
  unfold entName
  simp only [h]
  rfl

end Mangle

namespace Elab

theorem mangleCtx_cls_global (env : Env) (c : ClassId) (n : String)
    (h : env.classKeys.get? c = some (.named ⟨0⟩ n)) :
    env.mangleCtx.cls c = .ok { name := n, parent := .global } := by
  simp [Env.mangleCtx, h]
  rfl

theorem mangleCtx_cls_ns (env : Env) (c : ClassId) (sc : Lookup.ScopeId) (n : String) (m : Lookup.NsId)
    (h : env.classKeys.get? c = some (.named sc n)) (h0 : sc ≠ ⟨0⟩) (hs : env.nsOfScope sc = some m) :
    env.mangleCtx.cls c = .ok { name := n, parent := .ns m } := by
  simp [Env.mangleCtx, h, h0, hs]
  rfl

theorem mangleCtx_cls_member (env : Env) (c o : ClassId) (n : String)
    (h : env.classKeys.get? c = some (.member o n)) :
    env.mangleCtx.cls c = .ok { name := n, parent := .cls o } := by
  simp [Env.mangleCtx, h]
  rfl

theorem mangleCtx_enm_global (env : Env) (e : EnumId) (n : String)
    (h : env.enumKeys.get? e = some (.named ⟨0⟩ n)) :
    env.mangleCtx.enm e = .ok { name := n, parent := .global } := by
  simp [Env.mangleCtx, h]
  rfl

theorem mangleCtx_enm_ns (env : Env) (e : EnumId) (sc : Lookup.ScopeId) (n : String) (m : Lookup.NsId)
    (h : env.enumKeys.get? e = some (.named sc n)) (h0 : sc ≠ ⟨0⟩) (hs : env.nsOfScope sc = some m) :
    env.mangleCtx.enm e = .ok { name := n, parent := .ns m } := by
  simp [Env.mangleCtx, h, h0, hs]
  rfl

theorem mangleCtx_enm_member (env : Env) (e : EnumId) (o : ClassId) (n : String)
    (h : env.enumKeys.get? e = some (.member o n)) :
    env.mangleCtx.enm e = .ok { name := n, parent := .cls o } := by
  simp [Env.mangleCtx, h]
  rfl

theorem addLocal_none (env : Env) (n : String) (w : LocalWhat) (h : env.fnHere = none) :
    env.addLocal n w = env := by
  simp [Env.addLocal, h]

theorem addLocal_some (env : Env) (n : String) (w : LocalWhat) (f : Lookup.FunId) (h : env.fnHere = some f) :
    (env.addLocal n w).locals = env.locals ++ [{ fn := f, name := n, what := w }] := by
  simp [Env.addLocal, h]

/-- A list with two distinct elements has at least two. -/
theorem two_le_length {α : Type} (l : List α) (a b : α) (ha : a ∈ l) (hb : b ∈ l) (hne : a ≠ b) :
    2 ≤ l.length := by
  match l, ha, hb with
  | [x], ha, hb =>
    simp at ha hb
    exact absurd (ha.trans hb.symm) hne
  | _ :: _ :: _, _, _ => simp

/-- Two distinct local entities of one name in one function: the function has more than one local entity of
that name. -/
theorem localsNamed_two (env : Env) (l₁ l₂ : LocalEnt) (h₁ : l₁ ∈ env.locals) (h₂ : l₂ ∈ env.locals)
    (hf : l₁.fn = l₂.fn) (hn : l₁.name = l₂.name) (hw : l₁.what ≠ l₂.what) :
    2 ≤ (env.localsNamed l₁.fn l₁.name).length := by
  apply two_le_length _ l₁.what l₂.what _ _ hw
  · simp only [Env.localsNamed, List.mem_eraseDups, List.mem_map, List.mem_filter]
    exact ⟨l₁, ⟨h₁, by simp⟩, rfl⟩
  · simp only [Env.localsNamed, List.mem_eraseDups, List.mem_map, List.mem_filter]
    exact ⟨l₂, ⟨h₂, by simp [hf, hn]⟩, rfl⟩

/-- A local class whose function declares another local entity of its name stops (the discriminator). -/
theorem mangleCtx_cls_local_dup (env : Env) (c : ClassId) (sc : Lookup.ScopeId) (n : String) (f : Lookup.FunId)
    (h : env.classKeys.get? c = some (.named sc n)) (h0 : sc ≠ ⟨0⟩) (hs : env.nsOfScope sc = none)
    (hf : env.localFnOf (.cls c) = some f) (hd : (env.localsNamed f n).length ≠ 1) :
    ∃ why, env.mangleCtx.cls c = .error why := by
  simp [Env.mangleCtx, h, h0, hs, hf, hd]
  exact ⟨_, rfl⟩

/-- The same for a local enumeration. -/
theorem mangleCtx_enm_local_dup (env : Env) (e : EnumId) (sc : Lookup.ScopeId) (n : String) (f : Lookup.FunId)
    (h : env.enumKeys.get? e = some (.named sc n)) (h0 : sc ≠ ⟨0⟩) (hs : env.nsOfScope sc = none)
    (hf : env.localFnOf (.enm e) = some f) (hd : (env.localsNamed f n).length ≠ 1) :
    ∃ why, env.mangleCtx.enm e = .error why := by
  simp [Env.mangleCtx, h, h0, hs, hf, hd]
  exact ⟨_, rfl⟩

/-- A local class that is its function's only local entity of its name is named relative to the function. -/
theorem mangleCtx_cls_local (env : Env) (c : ClassId) (sc : Lookup.ScopeId) (n : String) (f : Lookup.FunId)
    (h : env.classKeys.get? c = some (.named sc n)) (h0 : sc ≠ ⟨0⟩) (hs : env.nsOfScope sc = none)
    (hf : env.localFnOf (.cls c) = some f) (hd : (env.localsNamed f n).length = 1) :
    env.mangleCtx.cls c = .ok { name := n, parent := .fn f } := by
  simp [Env.mangleCtx, h, h0, hs, hf, hd]
  rfl

/-- The events of a list before `a` are fewer than those before a later `b`, when `a` is one of them. -/
theorem filter_lt_length (l : List Nat) (a b : Nat) (hab : a < b) (ha : a ∈ l) :
    (l.filter (· < a)).length < (l.filter (· < b)).length := by
  induction l with
  | nil => simp at ha
  | cons x xs ih =>
    have sub : ∀ (ys : List Nat), (ys.filter (· < a)).length ≤ (ys.filter (· < b)).length := by
      intro ys
      induction ys with
      | nil => simp
      | cons y ys ihy =>
        by_cases hy : y < a
        · have : y < b := Nat.lt_trans hy hab
          simp [hy, this]
          omega
        · by_cases hyb : y < b
          · simp [hy, hyb]
            omega
          · simp [hy, hyb]
            omega
    rcases List.mem_cons.mp ha with rfl | hx
    · simp [hab]
      exact Nat.lt_succ_of_le (sub xs)
    · by_cases h1 : x < a
      · have : x < b := Nat.lt_trans h1 hab
        simp [h1, this]
        exact ih hx
      · by_cases h2 : x < b
        · simp [h1, h2]
          exact Nat.lt_succ_of_lt (ih hx)
        · simp [h1, h2]
          exact ih hx

/-- Of two unnamed members of one class, the one declared first gets the smaller number. -/
theorem unnamedIndex_lt (env : Env) (o : ClassId) (a b : Nat) (hab : a < b) (ha : a ∈ env.unnamedOf o) :
    env.unnamedIndex o a < env.unnamedIndex o b :=
  filter_lt_length _ a b hab ha

/-- Distinct unnamed members of one class get distinct numbers. -/
theorem unnamedIndex_ne (env : Env) (o : ClassId) (a b : Nat) (hab : a ≠ b)
    (ha : a ∈ env.unnamedOf o) (hb : b ∈ env.unnamedOf o) :
    env.unnamedIndex o a ≠ env.unnamedIndex o b := by
  rcases Nat.lt_or_gt_of_ne hab with h | h
  · exact Nat.ne_of_lt (unnamedIndex_lt env o a b h ha)
  · exact Nat.ne_of_gt (unnamedIndex_lt env o b a h hb)

end Elab
end Cxx
