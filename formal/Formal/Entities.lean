import Formal.Overload
import Cxx.Sema.Elab
import Cxx.Syntax.Parser
/-! Functions as entities with IDs (MODEL.md 3; `Cxx/Sema/Entities.lean`, `Cxx/Sema/Elab.lean`).

- `same_refl`, `same_symm`: the rule of identity of keys (`Fun.same`) is reflexive and symmetric.
- `declare_spec`: the ID a declaration gets names an entry whose key it has, and no earlier entry
  has its key ([basic.link]/8).
- `declare_idem`, `declare_redecl`: a key declared again, or a key that corresponds to the same
  entries as the first declaration's, gets the same ID and leaves the table as it is: the
  declarations of one function map to one ID.
- `declare_stable`: entries are never changed, so an ID once given keeps naming its function.
- `declare_reduced`: no entry has the key of an earlier entry (invariant E1 of MODEL.md 3: no two
  IDs for one function, so none is ever merged).
- `def?_fn`: the definition the machine runs for a call of `f` is a definition of `f`.
- `choose_best`: the index overload resolution selects (`Elab.choose`) is that of the viable
  candidate better than every other ([over.match.best.general]/2), whose function's ID the call
  carries.

The equality-keyed tables the generator writes (`Cxx/Table.lean`; the tables of classes and of
enumerations, `Classes` and `Enums` in `Events.lean`), once for all of them:

- `Table.declare_get`: the ID a declaration gets names an entry whose key is the declaration's.
- `Table.declare_found`: a declaration whose key equals an entry's gets that entry's ID and adds no
  entry.
- `Table.declare_stable`, `Table.declareAll_stable`: entries never change, so an ID once given stays
  valid, naming the same key, as the table grows.
- `Table.declare_distinct`: no two entries have equal keys (E1: one entity, one ID).
- `Table.find?_declare`: a key `find?` finds an entry for gets that entry's ID from `declare`, which
  adds no entry.
- `Table.declare_ne`: declarations of two different keys get two different IDs.
- `classes_declare_found`, `enums_declare_found`, `vars_declare_found` and the like: the same of
  `Classes`, `Enums` and `Vars`, which are that table.
- `vars_static_def`: the definition of a static data member outside its class, whose key
  `member(cls, name)` its declaration in the class put in the table, which semantic analysis checks
  with `find?` (`staticDef` in `Elab.lean`), gets that declaration's variable and adds no entry
  ([class.static.data]/3, [basic.link]/8).
- `vars_local_ne`: two variables without linkage keyed by the events of two declarations are two
  entries.
- (S26) `declareUsing_tables`, `usingDecl_env`: a using-declaration adds no entry to any table, the
  parser's (namespaces, classes, enumerations) or semantic analysis's (functions, variables): it
  introduces no entity ([namespace.udecl]/2, note).
- (S27) `declareMemberUsing_tables`: neither does a member using-declaration, which declares no member
  ([class.mem.general]/4): the parser's tables are unchanged (semantic analysis's checks of it declare no
  function or variable). - (S28) `pastUsings_point`: moving analysis's point past member using-declarators changes nothing but
  the point, no table, entity or record, so a member using-declarator naming a member function adds no
  entry to any table and calls through it carry the named function's `FunId` (`candidates_in_set`).
- (S35) `usingEnumDeclaration_state`, `memberUsingEnumDeclaration_state`, `usingEnumDeclaration_tables`,
  `memberUsingEnumDeclaration_tables`: a using-enum-declaration commits using-declarator events only, of the
  innermost scope or of its class with its access, one using-declarator for each enumerator, and adds no entry
  to any table ([enum.udecl]/2; `usingDeclarator_state`, `memberUsingDeclarator_state`).
- (S36) `takeStatic_none`, `takeStatic_some`: without the keyword `static` among a declaration's tokens the
  parser takes none (the declaration is parsed as before), and otherwise it takes that one token, the others
  kept in their order; `anonUnionOk_names`, `anonUnionVar_spec`: the anonymous union variable the parser
  declares in a block or a namespace scope has the union's type and `static` as written, and its members'
  names are bound by the next events of the log, one per member in their order, and nothing else;
  `bindAnon_vars`, `foldl_bindAnon`, `elabAnon_spec`: semantic analysis gives it the variable of the key
  `anon(cls)` and binds each member's event to that variable, with static storage duration exactly when it
  has it ([class.union.anon]/1); `cLinkageGiven_internal`, `cLinkageGiven_static`, `cLinkageGiven_external`:
  a function whose name has internal linkage, a `static` one among them, gets no C language linkage
  ([dcl.link]/5), and the others as before; `redeclared_internal`, `linkageOk_static`, `linkageOk_not_static`:
  a redeclaration keeps the first declaration's linkage, and one declared `static` is accepted only after
  declarations that gave the name internal linkage ([dcl.stc]/6).
- (S30) `usingAssigns_from_base`: a using-declarator naming `operator=` adds no function either: each
  assignment operator it names is one of its base class's search for `operator=`, with that operator's
  `FunId` and class; `assignSet_own`: the class's own part of its search is its `assigns`, which the
  using-declarators leave as they are.
-/
namespace EntitiesProps
open Cxx Cxx.Lookup

theorem same_refl (k : Fun) : k.same k = true := by
  cases k <;> simp [Fun.same, objectCorresponds]

theorem objectCorresponds_symm (c c' : Bool) (q q' : RefQual) :
    objectCorresponds c c' q q' = objectCorresponds c' c q' q := by
  cases c <;> cases c' <;> rcases q with _ | ⟨_ | _⟩ <;> rcases q' with _ | ⟨_ | _⟩ <;> rfl

theorem same_symm (a b : Fun) : a.same b = b.same a := by
  cases a <;> cases b <;> simp only [Fun.same]
  case free.free n ps c ns n' ps' c' ns' =>
    rw [Bool.beq_comm (a := n), Bool.beq_comm (a := ps), Bool.beq_comm (a := ns), Bool.and_comm c]
  case method.method k n ps c q s k' n' ps' c' q' s' =>
    rw [objectCorresponds_symm c c' q q', Bool.beq_comm (a := k), Bool.beq_comm (a := n),
      Bool.beq_comm (a := ps), Bool.or_comm s]
  case ctor.ctor k ps k' ps' => rw [Bool.beq_comm (a := k), Bool.beq_comm (a := ps)]
  case dtor.dtor k k' => rw [Bool.beq_comm (a := k)]

/-- The ID a declaration with key `k` gets names an entry whose key it has, and no earlier entry of
the table has its key. -/
theorem declare_spec (t : Funs) (k : Fun) :
    ∃ e, (t.declare k).1.get? (t.declare k).2 = some e ∧ e.same k = true ∧
      ∀ j (hj : j < t.size), j < (t.declare k).2.val → t[j].same k = false := by
  unfold Funs.declare
  split
  · rename_i i h
    obtain ⟨hi, hp, hfirst⟩ := Array.findIdx?_eq_some_iff_getElem.mp h
    refine ⟨t[i], by simp [Funs.get?], hp, fun j hj hji => ?_⟩
    simpa using hfirst j hji
  · rename_i h
    have hnone := Array.findIdx?_eq_none_iff.mp h
    refine ⟨k, by simp [Funs.get?], same_refl k, fun j hj _ => hnone _ (Array.getElem_mem hj)⟩

/-- The position the table's search finds for a key it holds. -/
theorem findIdx_declare (t : Funs) (k : Fun) :
    (t.declare k).1.findIdx? (·.same k) = some (t.declare k).2.val := by
  unfold Funs.declare
  split
  · rename_i i h; exact h
  · rename_i h
    simp [Array.findIdx?_push, h, same_refl]

/-- Declaring a key again gives the same ID and leaves the table as it is. -/
theorem declare_idem (t : Funs) (k : Fun) : (t.declare k).1.declare k = t.declare k := by
  have h := findIdx_declare t k
  generalize t.declare k = r at h ⊢
  obtain ⟨t1, f⟩ := r
  simp only [Funs.declare, h]

/-- A redeclaration: a declaration whose key corresponds to the same entries of the table as the
first declaration's key does gets the same ID, and adds no entry. -/
theorem declare_redecl (t : Funs) (k k' : Fun)
    (h : ∀ e ∈ (t.declare k).1, e.same k' = e.same k) :
    (t.declare k).1.declare k' = t.declare k := by
  have hk := findIdx_declare t k
  obtain ⟨hi, hp, hfirst⟩ := Array.findIdx?_eq_some_iff_getElem.mp hk
  have hk' : (t.declare k).1.findIdx? (·.same k') = some (t.declare k).2.val := by
    apply Array.findIdx?_eq_some_iff_getElem.mpr
    refine ⟨hi, ?_, fun j hji => ?_⟩
    · rw [h _ (Array.getElem_mem hi)]; exact hp
    · rw [h _ (Array.getElem_mem _)]; exact hfirst j hji
  generalize t.declare k = r at hk' ⊢
  obtain ⟨t1, f⟩ := r
  simp only [Funs.declare, hk']

/-- Entries are never changed: an ID given before a declaration names the same function after it. -/
theorem declare_stable (t : Funs) (k : Fun) (i : Nat) (h : i < t.size) :
    (t.declare k).1[i]? = t[i]? := by
  unfold Funs.declare
  split
  · rfl
  · simp [Array.getElem?_push, Nat.ne_of_lt h]

/-- No entry has the key of a declaration of an earlier entry. -/
def Reduced (t : Funs) : Prop :=
  ∀ i j (hi : i < t.size) (hj : j < t.size), i < j → t[i].same t[j] = false

/-- Declarations keep the table reduced: one function, one ID (MODEL.md 3, E1). -/
theorem declare_reduced (t : Funs) (k : Fun) (h : Reduced t) : Reduced (t.declare k).1 := by
  unfold Funs.declare
  split
  · exact h
  · rename_i hn
    have hnone := Array.findIdx?_eq_none_iff.mp hn
    intro i j hi hj hij
    simp only [Array.size_push] at hi hj
    have hit : i < t.size := by omega
    rw [Array.getElem_push_lt hit]
    by_cases hjt : j < t.size
    · rw [Array.getElem_push_lt hjt]; exact h i j hit hjt hij
    · have : j = t.size := by omega
      subst this
      rw [Array.getElem_push_eq]
      exact hnone _ (Array.getElem_mem hit)

/-- The definition the machine runs for a call of `f` (`Program.def?`) is a definition of `f`. -/
theorem def?_fn (prog : Program) (f : FunId) (d : TFun) (h : prog.def? f = some d) : d.fn = f := by
  unfold Program.def? at h
  have := List.find?_some h
  simpa using this

/-- The candidate overload resolution selects: `choose` answers `.best k` only for the candidate `k`
of a viable entry that is better than every other ([over.match.best.general]/2, by
`Overload.select_correct`). Each call node then carries the ID of candidate `k`'s function. -/
theorem choose_best (viable : List (Nat × List Overload.Ics)) (k : Nat) (h : Elab.choose viable = .best k) :
    ∃ i s, viable[i]? = some (k, s) ∧
      Overload.IsBest (fun i j => Overload.betterFunction (((viable[i]?).map (·.2)).getD [])
        (((viable[j]?).map (·.2)).getD [])) (List.range viable.length) i := by
  unfold Elab.choose at h
  revert h
  cases hb : Overload.best (fun i j => Overload.betterFunction (((viable[i]?).map (·.2)).getD [])
      (((viable[j]?).map (·.2)).getD [])) (List.range viable.length) with
  | none => intro h; dsimp only at h; rw [hb] at h; simp only at h; split at h <;> cases h
  | some i =>
    intro h
    dsimp only at h; rw [hb] at h
    cases hv : viable[i]? with
    | none => simp [hv] at h
    | some p =>
      obtain ⟨k', s⟩ := p
      simp only [hv, Elab.Choice.best.injEq] at h
      subst h
      exact ⟨i, s, hv, (Overload.select_correct _ _ _).mp hb⟩

/-! ### Equality-keyed tables, once for all of them -/

namespace Table
open Cxx.Table

variable {κ : Type} [DecidableEq κ]

/-- No two entries have equal keys. -/
def Distinct (t : Array κ) : Prop :=
  ∀ i j (hi : i < t.size) (hj : j < t.size), i < j → t[i] ≠ t[j]

/-- The ID a declaration with key `k` gets names an entry whose key is `k`. -/
theorem declare_get (t : Array κ) (k : κ) : (declare t k).1[(declare t k).2]? = some k := by
  unfold declare
  split
  · rename_i i h
    obtain ⟨hi, hp, _⟩ := Array.findIdx?_eq_some_iff_getElem.mp h
    simp only [beq_iff_eq] at hp
    simp [hi, hp]
  · simp

/-- A declaration whose key equals entry `i`'s gets ID `i` and leaves the table as it is. -/
theorem declare_found (t : Array κ) (k : κ) (h : Distinct t) (i : Nat) (hi : i < t.size) (he : t[i] = k) :
    declare t k = (t, i) := by
  have hf : t.findIdx? (· == k) = some i := by
    apply Array.findIdx?_eq_some_iff_getElem.mpr
    refine ⟨hi, by simp [he], fun j hji => ?_⟩
    have hne := h j i (by omega) hi hji
    rw [he] at hne
    simpa using hne
  simp [declare, hf]

/-- Entries are never changed: an ID given before a declaration names the same key after it. -/
theorem declare_stable (t : Array κ) (k : κ) (i : Nat) (h : i < t.size) :
    (declare t k).1[i]? = t[i]? := by
  unfold declare
  split
  · rfl
  · simp [Array.getElem?_push, Nat.ne_of_lt h]

/-- The table only grows. -/
theorem declare_size (t : Array κ) (k : κ) : t.size ≤ (declare t k).1.size := by
  unfold declare
  split
  · exact Nat.le_refl _
  · simp

/-- An ID once given stays valid, naming the same key, after any declarations. -/
theorem declareAll_stable (ks : List κ) : ∀ (t : Array κ) (i : Nat), i < t.size →
    (ks.foldl (fun t k => (declare t k).1) t)[i]? = t[i]?
  | t, i, h => by
    induction ks generalizing t with
    | nil => rfl
    | cons k ks ih =>
      simp only [List.foldl_cons]
      rw [ih _ (Nat.lt_of_lt_of_le h (declare_size t k)), declare_stable t k i h]

/-- Declarations keep the keys of the entries distinct (MODEL.md 3, E1). -/
theorem declare_distinct (t : Array κ) (k : κ) (h : Distinct t) : Distinct (declare t k).1 := by
  unfold declare
  split
  · exact h
  · rename_i hn
    have hnone := Array.findIdx?_eq_none_iff.mp hn
    intro i j hi hj hij
    simp only [Array.size_push] at hi hj
    have hit : i < t.size := by omega
    rw [Array.getElem_push_lt hit]
    by_cases hjt : j < t.size
    · rw [Array.getElem_push_lt hjt]; exact h i j hit hjt hij
    · have : j = t.size := by omega
      subst this
      rw [Array.getElem_push_eq]
      have := hnone _ (Array.getElem_mem hit)
      simpa using this

/-- A key with an entry, as `find?` gives it, gets that entry from `declare`, which leaves the table as
it is. -/
theorem find?_declare (t : Array κ) (k : κ) (i : Nat) (h : find? t k = some i) : declare t k = (t, i) := by
  simp only [find?] at h
  simp [declare, h]

/-- On a table without repeated keys, `find?` finds the entry of a key. -/
theorem find?_found (t : Array κ) (k : κ) (h : Distinct t) (i : Nat) (hi : i < t.size) (he : t[i] = k) :
    find? t k = some i := by
  apply Array.findIdx?_eq_some_iff_getElem.mpr
  refine ⟨hi, by simp [he], fun j hji => ?_⟩
  have hne := h j i (by omega) hi hji
  rw [he] at hne
  simpa using hne

/-- After a declaration, `find?` finds its key at the ID it got. -/
theorem find?_after_declare (t : Array κ) (k : κ) (h : Distinct t) :
    find? (declare t k).1 k = some (declare t k).2 := by
  have hg := declare_get t k
  have hlt : (declare t k).2 < (declare t k).1.size := by
    rcases Nat.lt_or_ge (declare t k).2 (declare t k).1.size with h | h
    · exact h
    · rw [Array.getElem?_eq_none h] at hg; cases hg
  apply find?_found _ k (declare_distinct t k h) _ hlt
  rw [Array.getElem?_eq_some_iff] at hg
  exact hg.2

/-- Declarations of two different keys, one after the other, get two different IDs. -/
theorem declare_ne (t : Array κ) (k k' : κ) (hk : k ≠ k') :
    (declare t k).2 ≠ (declare (declare t k).1 k').2 := by
  intro heq
  have h1 := declare_get t k
  have h2 := declare_get (declare t k).1 k'
  have hlt : (declare t k).2 < (declare t k).1.size := by
    rcases Nat.lt_or_ge (declare t k).2 (declare t k).1.size with h | h
    · exact h
    · rw [Array.getElem?_eq_none h] at h1; cases h1
  rw [← heq, declare_stable _ k' _ hlt, h1] at h2
  exact hk (Option.some.inj h2)

end Table

/-! The tables of classes and of enumerations are that table. -/

theorem classes_declare_get (t : Classes) (k : ClassKey) :
    (t.declare k).1.get? (t.declare k).2 = some k := Table.declare_get t k

theorem classes_declare_found (t : Classes) (k : ClassKey) (h : Table.Distinct t) (i : Nat) (hi : i < t.size)
    (he : t[i] = k) : t.declare k = (t, ⟨i⟩) := by
  simp [Classes.declare, Table.declare_found t k h i hi he]

theorem classes_declare_stable (t : Classes) (k : ClassKey) (c : ClassId) (h : c.val < t.size) :
    (t.declare k).1.get? c = t.get? c := Table.declare_stable t k c.val h

theorem classes_declare_distinct (t : Classes) (k : ClassKey) (h : Table.Distinct t) :
    Table.Distinct (t.declare k).1 := Table.declare_distinct t k h

theorem enums_declare_get (t : Enums) (k : EnumKey) :
    (t.declare k).1.get? (t.declare k).2 = some k := Table.declare_get t k

theorem enums_declare_found (t : Enums) (k : EnumKey) (h : Table.Distinct t) (i : Nat) (hi : i < t.size)
    (he : t[i] = k) : t.declare k = (t, ⟨i⟩) := by
  simp [Enums.declare, Table.declare_found t k h i hi he]

theorem enums_declare_stable (t : Enums) (k : EnumKey) (e : EnumId) (h : e.val < t.size) :
    (t.declare k).1.get? e = t.get? e := Table.declare_stable t k e.val h

theorem enums_declare_distinct (t : Enums) (k : EnumKey) (h : Table.Distinct t) :
    Table.Distinct (t.declare k).1 := Table.declare_distinct t k h

/-! So is the table of variables. -/

theorem vars_declare_get (t : Vars) (k : VarKey) :
    (t.declare k).1.get? (t.declare k).2 = some k := Table.declare_get t k

theorem vars_declare_found (t : Vars) (k : VarKey) (h : Table.Distinct t) (i : Nat) (hi : i < t.size)
    (he : t[i] = k) : t.declare k = (t, ⟨i⟩) := by
  simp [Vars.declare, Table.declare_found t k h i hi he]

/-- An ID once given stays valid, naming the same variable, after another declaration. -/
theorem vars_declare_stable (t : Vars) (k : VarKey) (v : VarId) (h : v.val < t.size) :
    (t.declare k).1.get? v = t.get? v := Table.declare_stable t k v.val h

theorem vars_declare_distinct (t : Vars) (k : VarKey) (h : Table.Distinct t) :
    Table.Distinct (t.declare k).1 := Table.declare_distinct t k h

/-- The definition of a static data member of class `cls` outside it: once `find?` has found the
entry of `member(cls, name)` that its declaration in the class added, declaring the definition's key
gives that entry's variable and adds no entry ([class.static.data]/3, [basic.link]/8). -/
theorem vars_static_def (t : Vars) (cls : ClassId) (name : String) (v : VarId)
    (h : t.find? (.member cls name) = some v) : t.declare (.member cls name) = (t, v) := by
  simp only [Vars.find?, Option.map_eq_some_iff] at h
  obtain ⟨i, hi, rfl⟩ := h
  simp [Vars.declare, Table.find?_declare t _ i hi]

/-- The entry `find?` finds has the key looked for. -/
theorem vars_find_get (t : Vars) (k : VarKey) (v : VarId) (h : t.find? k = some v) : t.get? v = some k := by
  have hd := vars_declare_get t k
  simp only [Vars.find?, Option.map_eq_some_iff] at h
  obtain ⟨i, hi, rfl⟩ := h
  simp only [Vars.declare, Table.find?_declare t k i hi] at hd
  exact hd

/-- Two variables without linkage, of the declarations with events `e` and `e'` ([basic.link]/7, /8),
are two entries of the table when the events are two. -/
theorem vars_local_ne (t : Vars) (e e' : EventId) (h : e ≠ e') :
    (t.declare (.local e)).2 ≠ ((t.declare (.local e)).1.declare (.local e')).2 := by
  intro heq
  apply Table.declare_ne t (VarKey.local e) (VarKey.local e') (fun hk => h (VarKey.local.inj hk))
  simpa [Vars.declare] using congrArg VarId.val heq


/-! ### Namespaces (S24)

A namespace is an entity whose ID the parser decides from its key, the scope of the namespace its
definition inhabits and its name (`State.introduceNamespace`, `Parse.namespaceDef`). -/

theorem namespaces_declare_get (t : Namespaces) (k : NsKey) :
    (t.declare k).1.get? (t.declare k).2 = some k := Table.declare_get t k

theorem namespaces_declare_distinct (t : Namespaces) (k : NsKey) (h : Table.Distinct t) :
    Table.Distinct (t.declare k).1 := Table.declare_distinct t k h

/-- The definition that introduces a namespace puts its key in the table at the ID it gets
([namespace.def.general]/2). -/
theorem introduceNamespace_table (st : State) (n : String) :
    (st.introduceNamespace n).1.namespaces = (st.namespaces.declare (.named st.innermost.id n)).1 ∧
    (st.introduceNamespace n).2 = (st.namespaces.declare (.named st.innermost.id n)).2 := by
  unfold State.introduceNamespace
  dsimp only
  generalize st.namespaces.declare (.named st.innermost.id n) = r
  obtain ⟨t, ns⟩ := r
  exact ⟨rfl, rfl⟩

/-- A namespace extended by a later definition gets the ID of its first one: a definition of the
name in the same scope has the key the first one put in the table, which `find?` finds at that ID
(the parser's check of the namespace its lookup found, `Parse.namespaceDef`), and declaring it again
adds no entry ([namespace.def.general]/2, [basic.link]/8). -/
theorem namespace_extend_id (st : State) (n : String) (h : Table.Distinct st.namespaces) :
    let st' := (st.introduceNamespace n).1
    let ns := (st.introduceNamespace n).2
    st'.namespaces.find? (.named st.innermost.id n) = some ns ∧
    st'.namespaces.declare (.named st.innermost.id n) = (st'.namespaces, ns) := by
  obtain ⟨ht, hn⟩ := introduceNamespace_table st n
  simp only [ht, hn]
  have hf := Table.find?_after_declare st.namespaces (NsKey.named st.innermost.id n) h
  refine ⟨by simp [Namespaces.find?, Namespaces.declare, hf], ?_⟩
  simp only [Namespaces.declare]
  rw [Table.find?_declare _ _ _ hf]

/-- A namespace scope entered again is the innermost scope, and the innermost namespace scope. -/
theorem reenter_innermost (st : State) (sc : Scope) : (st.reenter sc).innermost = sc := rfl

theorem reenter_innermostNs (st : State) (sc : Scope) (ns : NsId) (h : sc.region = .namedNs ns) :
    (st.reenter sc).innermostNs = sc := by
  simp [State.innermostNs, State.reenter, List.find?, h]

/-- A declaration in a later part of a namespace gets the entity of a corresponding declaration in an
earlier part: the scope of every part is the one the first definition opened, entered again, so a
class (or an enumeration, by `ClassKey.toEnum`) named there has the key `named(scope, name)` of the
earlier part's ([basic.scope.namespace]/1, [basic.link]/8), and a declaration with that key gets the
earlier entry's ID. -/
theorem later_part_class (st : State) (sc : Scope) (ns : NsId) (h : sc.region = .namedNs ns) (n : String)
    (hn : n ≠ "") (hd : Table.Distinct st.classes) (c : ClassId) (hc : st.classes.find? (.named sc.id n) = some c) :
    ((st.reenter sc).keyHere n = .named sc.id n) ∧ ((st.reenter sc).declareClassKey (.named sc.id n)).2 = c := by
  constructor
  · simp [State.keyHere, State.reenter, State.innermost, h, hn]
  · simp only [Classes.find?, Option.map_eq_some_iff] at hc
    obtain ⟨i, hi, rfl⟩ := hc
    simp [State.declareClassKey, State.reenter, Classes.declare, Table.find?_declare _ _ _ hi]

/-- And a function declared in a later part has the key of the earlier part's declaration: its
namespace is the innermost namespace scope's, the one entered again ([basic.link]/8). -/
theorem later_part_fun (st : State) (sc : Scope) (ns : NsId) (h : sc.region = .namedNs ns) :
    Parse.nsOf (st.reenter sc).innermostNs = some ns := by
  rw [reenter_innermostNs st sc ns h]
  simp [Parse.nsOf, h]

/-! ### Unnamed namespaces, aliases and using-directives (S25) -/

/-- The first unnamed-namespace-definition of a scope puts the key `unnamed(scope)` in the table at the
ID it gets ([namespace.unnamed]/1). -/
theorem introduceUnnamed_table (st : State) (i : Bool) :
    (st.introduceUnnamed i).1.namespaces = (st.namespaces.declare (.unnamed st.innermost.id)).1 ∧
    (st.introduceUnnamed i).2 = (st.namespaces.declare (.unnamed st.innermost.id)).2 := by
  unfold State.introduceUnnamed
  dsimp only
  generalize st.namespaces.declare (.unnamed st.innermost.id) = r
  obtain ⟨t, ns⟩ := r
  exact ⟨rfl, rfl⟩

/-- Every unnamed-namespace-definition of one scope names one namespace: after the first, the key of the
scope's unnamed namespace is found at its ID, which is what a later definition there gets
(`Parse.namespaceDef` finds it with `find?`), and declaring it again adds no entry
([namespace.unnamed]/1: one unique identifier per translation unit). -/
theorem unnamed_extend_id (st : State) (i : Bool) (h : Table.Distinct st.namespaces) :
    let st' := (st.introduceUnnamed i).1
    let ns := (st.introduceUnnamed i).2
    st'.namespaces.find? (.unnamed st.innermost.id) = some ns ∧
    st'.namespaces.declare (.unnamed st.innermost.id) = (st'.namespaces, ns) := by
  obtain ⟨ht, hn⟩ := introduceUnnamed_table st i
  simp only [ht, hn]
  have hf := Table.find?_after_declare st.namespaces (NsKey.unnamed st.innermost.id) h
  refine ⟨by simp [Namespaces.find?, Namespaces.declare, hf], ?_⟩
  simp only [Namespaces.declare]
  rw [Table.find?_declare _ _ _ hf]

/-- A using-directive declares no namespace: the table is unchanged by it ([namespace.udir]/4, note: it
introduces no name). -/
theorem usingDirective_table (st : State) (ns : NsId) (s : ScopeId) (i : Bool) :
    (st.usingDirective ns s i).namespaces = st.namespaces := rfl

/-- A namespace alias introduces no namespace: the table after a namespace-alias-definition is the one
before it ([namespace.alias]/4: its underlying entity is the namespace it denotes). -/
theorem namespaceAlias_table (st st' : State) (ts rest : List Lex.Token) (h : Parse.namespaceAlias st ts = .ok (st', rest)) :
    st'.namespaces = st.namespaces := by
  unfold Parse.namespaceAlias at h
  split at h
  · simp only [bind, Except.bind] at h
    split at h
    · simp at h
    · split at h
      · simp at h
      · split at h
        · split at h
          · simp at h
          · simp only [pure, Except.pure, Except.ok.injEq, Prod.mk.injEq] at h
            obtain ⟨rfl, -⟩ := h
            unfold State.declare State.add
            split <;> rfl
        · split at h
          · simp only [pure, Except.pure, Except.ok.injEq, Prod.mk.injEq] at h
            obtain ⟨rfl, -⟩ := h
            rfl
          · simp [Parse.fail] at h
        · simp [Parse.fail] at h
  · simp [Parse.fail] at h

/-! ### Using-declarations (S26) -/

/-- A using-declarator's events add no entry to any table of the parser's: committing the events that bind
its name to the declarations it names (`State.declareUsing`, which `Parse.usingDeclaration` commits) leaves
the tables of namespaces, classes and enumerations as they were (MODEL.md 3: it introduces no entity). -/
theorem declareUsing_tables (st : State) (m : String) (named : List (EventId × Lookup.Kind)) :
    (st.declareUsing m named).namespaces = st.namespaces ∧ (st.declareUsing m named).classes = st.classes ∧
      (st.declareUsing m named).enums = st.enums := by
  unfold State.declareUsing
  generalize st.innermost.id = here
  induction named generalizing st with
  | nil => exact ⟨rfl, rfl, rfl⟩
  | cons x xs ih =>
    simp only [List.foldl_cons]
    exact ih (st.add (.usingDecl here m x.2 x.1))

/-- Nor does semantic analysis of it: it leaves its environment unchanged, so the tables of functions and
variables, whose entries the declarations it names have (MODEL.md 3: the name denotes their entities). -/
theorem usingDecl_env (env env' : Elab.Env) (u : UsingDecl) (h : env.usingDecl u = .ok env') : env' = env := by
  unfold Elab.Env.usingDecl at h
  simp only [bind, Except.bind, pure, Except.pure] at h
  repeat' (first | (split at h) | (simp only [Elab.err] at h; contradiction))
  all_goals (first | (simp only [Except.ok.injEq] at h; exact h.symm) | (simp [Elab.err] at h) | skip)

theorem declareMemberUsing_tables (st : State) (c : ClassId) (a : Access) (m : String) (named : List (EventId × Lookup.Kind)) :
    (st.declareMemberUsing c a m named).namespaces = st.namespaces ∧ (st.declareMemberUsing c a m named).classes = st.classes ∧
      (st.declareMemberUsing c a m named).enums = st.enums := by
  unfold State.declareMemberUsing
  induction named generalizing st with
  | nil => exact ⟨rfl, rfl, rfl⟩
  | cons x xs ih =>
    simp only [List.foldl_cons]
    exact ih (st.add (.memberUsing c a m x.2 x.1))

/-- (S28) Moving analysis's point past member using-declarators (`Elab.Env.pastUsings`) changes nothing
but the point: no entry of any table, no entity, no record (MODEL.md 3: a using-declaration introduces
no entity). -/
theorem past_point (env : Elab.Env) (i : Nat) : env.past i = { env with point := max env.point (i + 1) } := rfl

theorem foldl_past (is : List Nat) : ∀ env : Elab.Env, ∃ p, is.foldl Elab.Env.past env = { env with point := p } := by
  induction is with
  | nil => intro env; exact ⟨env.point, rfl⟩
  | cons i is ih =>
    intro env
    obtain ⟨p, hp⟩ := ih (env.past i)
    refine ⟨p, ?_⟩
    rw [List.foldl_cons, hp]
    rfl

theorem pastUsings_point (env : Elab.Env) (c : ClassId) (us : List MemberUsing) :
    ∃ p, env.pastUsings c us = { env with point := p } := by
  unfold Elab.Env.pastUsings
  induction us generalizing env with
  | nil => exact ⟨env.point, rfl⟩
  | cons u us ih =>
    simp only [List.foldl_cons]
    obtain ⟨p, hp⟩ := foldl_past (env.usingEvents c u) env
    obtain ⟨q, hq⟩ := ih (List.foldl Elab.Env.past env (env.usingEvents c u))
    refine ⟨q, ?_⟩
    rw [hq, hp]
    try rfl

/-! (S29) Inheriting constructors ([namespace.udecl]/2, /13; MODEL.md 3: no entity). -/

/-- Computing the constructors a class inherits changes no table: the functions, the variables and the
other entities' tables are as they were; only the class's record gains them. -/
theorem inheritCtors_tables (env env' : Elab.Env) (d : ClassDef) (info : Elab.ClassInfo) (own : List Elab.CtorInfo)
    (h : Elab.inheritCtors env d info own = .ok env') :
    env'.fns = env.fns ∧ env'.vars = env.vars ∧ env'.methods = env.methods := by
  unfold Elab.inheritCtors at h
  split at h
  · simp only [pure, Except.pure, Except.ok.injEq] at h
    subst h
    exact ⟨rfl, rfl, rfl⟩
  · simp only [pure, Except.pure, bind, Except.bind, Except.ok.injEq] at h
    subst h
    exact ⟨rfl, rfl, rfl⟩

/-- Without a using-declarator that names constructors, the class inherits none: the environment is S28's. -/
theorem inheritCtors_none (env : Elab.Env) (d : ClassDef) (info : Elab.ClassInfo) (own : List Elab.CtorInfo)
    (h : d.inherits = []) : Elab.inheritCtors env d info own = .ok env := by
  unfold Elab.inheritCtors
  simp [h, pure, Except.pure]

/-- Each constructor the class inherits through a base class is a constructor of that base class, with its
`FunId` and its parameters (MODEL.md 3: no new function; the machine runs the base class's definition), and
none corresponds to one of the class's own constructors ([namespace.udecl]/11: hiding only removes). -/
theorem inheritedRaw_from_base (env : Elab.Env) (d : ClassDef) (own : List Elab.CtorInfo)
    (x : Elab.CtorInfo × ClassId × List (List Nat)) (hx : x ∈ Elab.inheritedRaw env d own) :
    ∃ u ∈ d.inherits, ∃ bi, env.cls? u.base = some bi ∧ x.1 ∈ bi.ctors ∧ ¬ (own.any (·.params == x.1.params)) := by
  unfold Elab.inheritedRaw at hx
  obtain ⟨u, hu, hm⟩ := List.mem_flatMap.mp hx
  refine ⟨u, hu, ?_⟩
  split at hm
  · rename_i j bi _ hb
    obtain ⟨c, hc, hf⟩ := List.mem_filterMap.mp hm
    refine ⟨bi, hb, ?_⟩
    split at hf
    · contradiction
    · rename_i hnot
      simp only [Option.some.injEq] at hf
      subst hf
      exact ⟨hc, hnot⟩
  · simp at hm

/-- The constructors the class inherits are those `inheritedRaw` gives, by their functions: each has the
function, the parameters, `explicit` and deletedness of a constructor of a base class
(`inheritedRaw_from_base`), so no function is added. -/
theorem inheritedOf_from_raw (env : Elab.Env) (d : ClassDef) (info : Elab.ClassInfo) (own : List Elab.CtorInfo)
    (c : Elab.CtorInfo) (hc : c ∈ Elab.inheritedOf env d info own) :
    ∃ x ∈ Elab.inheritedRaw env d own, c.fn = x.1.fn ∧ c.params = x.1.params ∧ c.explicit = x.1.explicit ∧
      c.deleted = x.1.deleted ∧ c.access = x.1.access := by
  unfold Elab.inheritedOf at hc
  obtain ⟨f, _, hf⟩ := List.mem_filterMap.mp hc
  simp only at hf
  match hh : (List.filter (fun x => x.1.fn == f) (Elab.inheritedRaw env d own)).head? with
  | none => rw [hh] at hf; simp at hf
  | some y =>
    rw [hh] at hf
    simp only [Option.map_some, Option.some.injEq] at hf
    subst hf
    have hy : y ∈ List.filter (fun x => x.1.fn == f) (Elab.inheritedRaw env d own) := List.mem_of_mem_head? hh
    exact ⟨y, (List.mem_filter.mp hy).1, rfl, rfl, rfl, rfl, rfl⟩

/-- So every inherited constructor is a base class's constructor, which no constructor of the class hides. -/
theorem inheritedOf_from_base (env : Elab.Env) (d : ClassDef) (info : Elab.ClassInfo) (own : List Elab.CtorInfo)
    (c : Elab.CtorInfo) (hc : c ∈ Elab.inheritedOf env d info own) :
    ∃ u ∈ d.inherits, ∃ bi c', env.cls? u.base = some bi ∧ c' ∈ bi.ctors ∧ c.fn = c'.fn ∧ c.params = c'.params ∧
      ¬ (own.any (·.params == c'.params)) := by
  obtain ⟨x, hx, hfn, hps, _⟩ := inheritedOf_from_raw env d info own c hc
  obtain ⟨u, hu, bi, hb, hm, hn⟩ := inheritedRaw_from_base env d own x hx
  exact ⟨u, hu, bi, x.1, hb, hm, hfn, hps, hn⟩

/-! ### Using-declarators naming `operator=` (S30) -/

/-- A using-declarator naming `operator=` adds no function to the table (MODEL.md 3): each assignment operator
the checked using-declarators of class `x` name is one of the result of the search for `operator=` in the base
class its nested-name-specifier names, complete, with that operator's record, its `FunId` among it, and its
class, and none corresponds to one of the class's own as a member of `x` ([namespace.udecl]/11). -/
theorem usingAssigns_from_base (env : Elab.Env) (x : ClassId) (own : List Elab.AssignInfo) (us : List AssignUsing)
    (cs : List Elab.AssignCand) (h : Elab.checkAssignUsings env x (Elab.namedAssigns env x own us) = .ok cs) :
    ∀ c ∈ cs, ∃ u ∈ us, ∃ bi, env.cls? u.base = some bi ∧ ∃ c' ∈ bi.assignSet, c.a = c'.a ∧ c.cls = c'.cls ∧
      c.via = true ∧ ¬ (own.any fun o => (c.a.keyIn x).same (o.keyIn x)) := by
  intro c hc
  unfold Elab.checkAssignUsings at h
  split at h
  · simp only [Except.ok.injEq] at h
    subst h
    unfold Elab.namedCands at hc
    obtain ⟨⟨u, l⟩, hu, hm⟩ := List.mem_flatMap.mp hc
    obtain ⟨c', hc', he⟩ := List.mem_map.mp hm
    unfold Elab.namedAssigns at hu
    obtain ⟨u', hu', hue⟩ := List.mem_map.mp hu
    simp only [Prod.mk.injEq] at hue
    obtain ⟨rfl, rfl⟩ := hue
    have hf := List.mem_filter.mp hc'
    cases hb : env.cls? u'.base with
    | none => simp [hb] at hf
    | some bi =>
      refine ⟨u', hu', bi, hb, c', by simpa [hb] using hf.1, by rw [← he], by rw [← he], by rw [← he], ?_⟩
      rw [← he]
      simpa using hf.2
  · simp at h

/-- The class's own part of the result of the search for `operator=` is its `assigns`, the assignment operators
it declares and implicitly declares, when those its using-declarators name are marked as such (as
`usingAssigns_from_base` says they are): a using-declarator adds nothing to `assigns`, which triviality,
deletedness, [class.copy.assign]/2, /4 and the memberwise definitions read. -/
theorem assignSet_own (ci : Elab.ClassInfo) (h : ∀ c ∈ ci.usingAssigns, c.via = true) :
    (ci.assignSet.filter (!·.via)).map (·.a) = ci.assigns := by
  unfold Elab.ClassInfo.assignSet
  rw [List.filter_append, List.map_append]
  have h2 : ci.usingAssigns.filter (!·.via) = [] := List.filter_eq_nil_iff.mpr fun c hc => by simp [h c hc]
  rw [h2, List.map_nil, List.append_nil, List.filter_map]
  simp [Function.comp_def]

/-! ### Using-enum-declarations (S35) -/

/-- A conditional failure that succeeded took its other branch. -/
theorem ite_ok {α ε : Type} {c : Prop} [Decidable c] {e : ε} {y : Except ε α} {v : α}
    (h : (if c then Except.error e else y) = Except.ok v) : y = Except.ok v := by
  by_cases hc : c
  · simp [hc] at h
  · simpa [hc] using h

/-- `State.declareUsing`'s fold appends `usingDecl` events of its scope and name only, and changes nothing
but the log. -/
theorem foldl_usingDecl (here : ScopeId) (m : String) : ∀ (named : List (EventId × Lookup.Kind)) (st : State),
    ∃ ext, named.foldl (fun st (x : EventId × Lookup.Kind) => st.add (.usingDecl here m x.2 x.1)) st = { st with log := ext ++ st.log } ∧
      ∀ p ∈ ext, ∃ k t, p.2 = .usingDecl here m k t
  | [], st => ⟨[], by simp, by simp⟩
  | x :: xs, st => by
    obtain ⟨ext, h1, h2⟩ := foldl_usingDecl here m xs (st.add (.usingDecl here m x.2 x.1))
    refine ⟨ext ++ [(⟨st.len⟩, .usingDecl here m x.2 x.1)], ?_, ?_⟩
    · simp only [List.foldl_cons]; rw [h1]; simp [State.add]
    · intro p hp
      rcases List.mem_append.mp hp with hp | hp
      · exact h2 p hp
      · simp at hp; subst hp; exact ⟨_, _, rfl⟩

/-- `State.declareMemberUsing`'s fold appends `memberUsing` events of its class, access and name only, and
changes nothing but the log. -/
theorem foldl_memberUsing (c : ClassId) (a : Access) (m : String) : ∀ (named : List (EventId × Lookup.Kind)) (st : State),
    ∃ ext, named.foldl (fun st (x : EventId × Lookup.Kind) => st.add (.memberUsing c a m x.2 x.1)) st = { st with log := ext ++ st.log } ∧
      ∀ p ∈ ext, ∃ k t, p.2 = .memberUsing c a m k t
  | [], st => ⟨[], by simp, by simp⟩
  | x :: xs, st => by
    obtain ⟨ext, h1, h2⟩ := foldl_memberUsing c a m xs (st.add (.memberUsing c a m x.2 x.1))
    refine ⟨ext ++ [(⟨st.len⟩, .memberUsing c a m x.2 x.1)], ?_, ?_⟩
    · simp only [List.foldl_cons]; rw [h1]; simp [State.add]
    · intro p hp
      rcases List.mem_append.mp hp with hp | hp
      · exact h2 p hp
      · simp at hp; subst hp; exact ⟨_, _, rfl⟩

/-- A using-declarator at namespace or block scope that the parser accepts binds its name to the declarations
its lookup found, by `State.declareUsing` and nothing else ([namespace.udecl]/1, [basic.scope.pdecl]/4). -/
theorem usingDeclarator_state (st : State) (m : String) (f : Found) (c : Option ClassId) (ts : List Lex.Token)
    (u : UsingDecl) (st' : State) (h : Parse.usingDeclarator st m f c ts = .ok (u, st')) :
    st' = st.declareUsing m f.named := by
  unfold Parse.usingDeclarator at h
  simp only [Parse.fail, pure, Except.pure] at h
  repeat (replace h := ite_ok h)
  cases h; rfl

/-- So does a member using-declarator, by `State.declareMemberUsing`. -/
theorem memberUsingDeclarator_state (st : State) (cid : ClassId) (acc : Access) (place : Nat × Nat) (line : Nat)
    (m : String) (f : Found) (cls : Option ClassId) (base : Bool) (inac : List Nat) (ts : List Lex.Token)
    (u : MemberUsing) (st' : State) (h : Parse.memberUsingDeclarator st cid acc place line m f cls base inac ts = .ok (u, st')) :
    st' = st.declareMemberUsing cid acc m f.named := by
  unfold Parse.memberUsingDeclarator at h
  simp only [Parse.fail, pure, Except.pure] at h
  repeat (replace h := ite_ok h)
  cases h; rfl

/-- A fold whose every step only appends events of a kind to the log does so as a whole. -/
theorem foldlM_logOnly {α β : Type} (P : List Scope → Event → Prop) (g : α × State → β → Except Parse.Err (α × State))
    (hg : ∀ a st x r, g (a, st) x = .ok r → ∃ ext, r.2 = { st with log := ext ++ st.log } ∧ ∀ p ∈ ext, P st.scopes p.2) :
    ∀ (xs : List β) (a : α) (st : State) (r : α × State), xs.foldlM g (a, st) = .ok r →
      ∃ ext, r.2 = { st with log := ext ++ st.log } ∧ ∀ p ∈ ext, P st.scopes p.2
  | [], a, st, r, h => by
    simp only [List.foldlM_nil, pure, Except.pure, Except.ok.injEq] at h
    subst h; exact ⟨[], by simp, by simp⟩
  | x :: xs, a, st, r, h => by
    simp only [List.foldlM_cons, bind, Except.bind] at h
    cases hx : g (a, st) x with
    | error e => rw [hx] at h; cases h
    | ok r1 =>
      rw [hx] at h
      obtain ⟨ext1, h1, p1⟩ := hg a st x r1 hx
      obtain ⟨a1, st1⟩ := r1
      obtain ⟨ext2, h2, p2⟩ := foldlM_logOnly P g hg xs a1 st1 r h
      simp only at h1; subst h1
      refine ⟨ext2 ++ ext1, ?_, ?_⟩
      · rw [h2]; simp
      · intro p hp
        rcases List.mem_append.mp hp with hp | hp
        · exact p2 p hp
        · exact p1 p hp

/-- (S35) A using-enum-declaration at namespace or block scope ([enum.udecl]/2: a using-declaration for each
enumerator) commits `usingDecl` events of the innermost scope and nothing else: the scopes, the access
context and every table are as they were. -/
theorem usingEnumDeclaration_state (st : State) (ts : List Lex.Token) (us : List UsingDecl) (st' : State)
    (rest : List Lex.Token) (h : Parse.usingEnumDeclaration st ts = .ok ((us, st'), rest)) :
    ∃ ext, st' = { st with log := ext ++ st.log } ∧ ∀ p ∈ ext, ∃ m k t, p.2 = .usingDecl st.innermost.id m k t := by
  unfold Parse.usingEnumDeclaration at h
  simp only [bind, Except.bind] at h
  split at h
  · cases h
  rename_i v _
  split at h
  · cases h
  rename_i r hr
  simp only [pure, Except.pure, Except.ok.injEq, Prod.mk.injEq] at h
  obtain ⟨⟨-, rfl⟩, -⟩ := h
  have := foldlM_logOnly (fun scs e => ∃ m k t, e = .usingDecl (scs.headD { id := ⟨0⟩, region := .ns }).id m k t) _ ?_ _ _ _ _ hr
  · exact this
  intro a st x r hx
  simp only at hx
  split at hx
  · cases hx
  rename_i v hv
  simp only [pure, Except.pure, Except.ok.injEq] at hx
  subst hx
  obtain ⟨u, st1⟩ := v
  have hs := usingDeclarator_state _ _ _ _ _ _ _ hv
  subst hs
  obtain ⟨ext, he, hp⟩ := foldl_usingDecl st.innermost.id x.2
    (classify { st := st, lookup := .inScope v.1.2 } x.2).named st
  refine ⟨ext, ?_, fun p hp' => ?_⟩
  · exact he
  · obtain ⟨k, t, hk⟩ := hp p hp'
    exact ⟨x.2, k, t, hk⟩

/-- (S35) A using-enum-declaration that is a member-declaration commits `memberUsing` events of its class with
the access of its member-declaration ([namespace.udecl]/16) and nothing else. -/
theorem memberUsingEnumDeclaration_state (st : State) (cid : ClassId) (acc : Access) (place : Nat × Nat)
    (ts : List Lex.Token) (us : List MemberUsing) (st' : State) (rest : List Lex.Token)
    (h : Parse.memberUsingEnumDeclaration st cid acc place ts = .ok ((us, st'), rest)) :
    ∃ ext, st' = { st with log := ext ++ st.log } ∧ ∀ p ∈ ext, ∃ m k t, p.2 = .memberUsing cid acc m k t := by
  unfold Parse.memberUsingEnumDeclaration at h
  simp only [bind, Except.bind] at h
  split at h
  · cases h
  rename_i v _
  split at h
  · cases h
  rename_i r hr
  simp only [pure, Except.pure, Except.ok.injEq, Prod.mk.injEq] at h
  obtain ⟨⟨-, rfl⟩, -⟩ := h
  refine foldlM_logOnly (fun _ e => ∃ m k t, e = .memberUsing cid acc m k t) _ ?_ _ _ _ _ hr
  intro a st x r hx
  simp only at hx
  split at hx
  · cases hx
  rename_i v hv
  simp only [pure, Except.pure, Except.ok.injEq] at hx
  subst hx
  obtain ⟨u, st1⟩ := v
  have hs := memberUsingDeclarator_state _ _ _ _ _ _ _ _ _ _ _ _ _ hv
  subst hs
  obtain ⟨ext, he, hp⟩ := foldl_memberUsing cid acc x.2 _ st
  refine ⟨ext, he, fun p hp' => ?_⟩
  obtain ⟨k, t, hk⟩ := hp p hp'
  exact ⟨x.2, k, t, hk⟩

/-- (S35) So neither adds an entry to the tables of namespaces, classes or enumerations: a using-enum-declaration
introduces no entity ([namespace.udecl]/2, note; MODEL.md 3). -/
theorem usingEnumDeclaration_tables (st : State) (ts : List Lex.Token) (us : List UsingDecl) (st' : State)
    (rest : List Lex.Token) (h : Parse.usingEnumDeclaration st ts = .ok ((us, st'), rest)) :
    st'.namespaces = st.namespaces ∧ st'.classes = st.classes ∧ st'.enums = st.enums := by
  obtain ⟨ext, rfl, -⟩ := usingEnumDeclaration_state st ts us st' rest h
  exact ⟨rfl, rfl, rfl⟩

theorem memberUsingEnumDeclaration_tables (st : State) (cid : ClassId) (acc : Access) (place : Nat × Nat)
    (ts : List Lex.Token) (us : List MemberUsing) (st' : State) (rest : List Lex.Token)
    (h : Parse.memberUsingEnumDeclaration st cid acc place ts = .ok ((us, st'), rest)) :
    st'.namespaces = st.namespaces ∧ st'.classes = st.classes ∧ st'.enums = st.enums := by
  obtain ⟨ext, rfl, -⟩ := memberUsingEnumDeclaration_state st cid acc place ts us st' rest h
  exact ⟨rfl, rfl, rfl⟩

/-! ### `static` at namespace scope, anonymous unions of namespaces and static ones of blocks (S36) -/

/-- Without the keyword `static` among a declaration's tokens `takeStatic` takes none, so the declaration is
parsed as before S36 (`stat` false, the tokens as they are). -/
theorem takeStatic_none : ∀ (ts : List Lex.Token), (∀ t ∈ ts, t.tok ≠ .keyword "static") → Parse.takeStatic ts = none
  | [], _ => by simp [Parse.takeStatic]
  | t :: rest, h => by
    have ht := h t (by simp)
    have ih := takeStatic_none rest (fun x hx => h x (by simp [hx]))
    rcases t with ⟨tok, l, o⟩
    cases tok with
    | keyword k =>
      have hk : k ≠ "static" := fun e => ht (by simp [e])
      simp [Parse.takeStatic, ih]
    | _ => simp [Parse.takeStatic]

/-- `takeStatic` takes exactly one token, the keyword `static`, and keeps the others in their order. -/
theorem takeStatic_some : ∀ (ts ts' : List Lex.Token), Parse.takeStatic ts = some ts' →
    ∃ pre t post, ts = pre ++ t :: post ∧ ts' = pre ++ post ∧ t.tok = .keyword "static"
  | [], _, h => by simp [Parse.takeStatic] at h
  | t :: rest, ts', h => by
    rcases t with ⟨tok, l, o⟩
    cases tok with
    | keyword k =>
      by_cases hk : k = "static"
      · subst hk
        simp only [Parse.takeStatic, Option.some.injEq] at h
        exact ⟨[], _, rest, rfl, by simp [h], rfl⟩
      · simp only [Parse.takeStatic] at h
        split at h
        · rcases hr : Parse.takeStatic rest with _ | r
          · simp [hr] at h
          · simp only [hr, Option.map_some, Option.some.injEq] at h
            obtain ⟨pre, t, post, h1, h2, h3⟩ := takeStatic_some rest r hr
            subst h1 h2 h
            exact ⟨_ :: pre, t, post, rfl, rfl, h3⟩
        · simp at h
    | _ => simp [Parse.takeStatic] at h

/-- The names an anonymous union that the parser accepts binds are those of its members. -/
theorem anonUnionOk_names (d : ClassDef) (ts : List Lex.Token) (names : List String)
    (h : Parse.anonUnionOk d ts = .ok names) : names = d.members.map (·.name) := by
  unfold Parse.anonUnionOk at h
  simp only [Parse.fail] at h
  repeat (replace h := ite_ok h)
  cases h; rfl

/-- (S36) The anonymous union variable the parser declares, in a block or a namespace scope: an anonymous union
variable of the union's type, `static` as written, whose members' names are bound by the next events of the
log, one for each member in their order, as non-types, and nothing else ([class.union.anon]/1). -/
theorem anonUnionVar_spec (st : State) (d : ClassDef) (s : Bool) (ts : List Lex.Token) (v : VarDecl) (st' : State)
    (h : Parse.anonUnionVar st d s ts = .ok (v, st')) :
    v.anon = true ∧ v.static = s ∧ v.ty = .classT d.id ∧ v.name = "" ∧
      v.anonIds = (List.range d.members.length).map (st.len + ·) ∧
      st'.log = (Parse.declareAll st (d.members.map fun m => (m.name, Lookup.Kind.nonType))).log := by
  unfold Parse.anonUnionVar at h
  simp only [bind, Except.bind] at h
  split at h
  · cases h
  rename_i names hn
  have hnames := anonUnionOk_names d ts names hn
  subst hnames
  split at h
  · cases h
  simp only [pure, Except.pure, Except.ok.injEq, Prod.mk.injEq] at h
  obtain ⟨rfl, rfl⟩ := h
  simp [List.map_map, Function.comp_def]

/-- (S36) [dcl.link]/5: a function whose name has internal linkage, explicitly `static` among them, is given no
C language linkage by a linkage-specification, so by [dcl.link]/7 it is one entity with no declaration of
another namespace. -/
theorem cLinkageGiven_internal (inSpec : Bool) : Elab.cLinkageGiven inSpec true = false := by
  simp [Elab.cLinkageGiven]

theorem cLinkageGiven_static (inSpec ns before : Bool) : Elab.cLinkageGiven inSpec (ns || true || before) = false := by
  simp [Elab.cLinkageGiven]

/-- Without `static`, before or here, and outside namespaces with internal linkage, the linkage-specification's
C language linkage is given as before S36. -/
theorem cLinkageGiven_external (inSpec : Bool) : Elab.cLinkageGiven inSpec false = inSpec := by
  simp [Elab.cLinkageGiven]

/-- (S36) [dcl.stc]/6: a redeclaration keeps the linkage of the first declaration, and one declared `static`
is accepted only where that linkage is internal. -/
theorem redeclared_internal (old : Elab.FunSig) (d : Bool) (ds : List (Option TExpr)) (ids : List Nat) :
    (old.redeclared d ds ids).internal = old.internal ∧ (old.redeclared d ds ids).cLinkage = old.cLinkage ∧
      (old.redeclared d ds ids).fn = old.fn := ⟨rfl, rfl, rfl⟩

theorem linkageOk_static (old : Elab.FunSig) (h : old.linkageOk true = true) : old.internal = true := by
  simpa [Elab.FunSig.linkageOk] using h

theorem linkageOk_not_static (old : Elab.FunSig) : old.linkageOk false = true := by
  simp [Elab.FunSig.linkageOk]

/-! ### Anonymous union variables of namespaces and static ones of blocks (S36) -/

/-- Binding the members of an anonymous union changes no table of variables. -/
theorem bindAnon_vars (env : Elab.Env) (u : Elab.ClassInfo) (ids : List Nat) (id : VarId) (g : Bool) :
    (env.bindAnon u ids id g).vars = env.vars := by
  unfold Elab.Env.bindAnon
  generalize u.members.zipIdx.zip ids = l
  induction l generalizing env with
  | nil => rfl
  | cons x xs ih => simp only [List.foldl_cons]; rw [ih]; rfl

/-- The fold of `bindAnon`: every event it reaches, and every one bound so before, is bound to the variable. -/
theorem foldl_bindAnon (u : Elab.ClassInfo) (id : VarId) (g : Bool) :
    ∀ (l : List ((Elab.MemberInfo × Nat) × Nat)) (env : Elab.Env) (done : List Nat),
      (∀ i ∈ done, ∃ v, env.entity i = some v ∧ v.var = some id ∧ v.global = g) →
      ∀ i ∈ done ++ l.map (·.2), ∃ v,
        (l.foldl (fun env (x : (Elab.MemberInfo × Nat) × Nat) =>
          env.bind (some x.2) { var := some id, const := x.1.1.const, ty := x.1.1.ty, global := g, level := env.level, tryLevel := env.tryLevel,
                                bit := x.1.1.width, anonOf := some (u.id, x.1.2) }) env).entity i = some v ∧
          v.var = some id ∧ v.global = g
  | [], env, done, h => by simpa using h
  | x :: xs, env, done, h => by
    intro i hi
    have := foldl_bindAnon u id g xs
      (env.bind (some x.2) { var := some id, const := x.1.1.const, ty := x.1.1.ty, global := g, level := env.level, tryLevel := env.tryLevel,
                             bit := x.1.1.width, anonOf := some (u.id, x.1.2) }) (done ++ [x.2]) (by
        intro j hj
        simp only [Elab.Env.entity, Elab.Env.bind, List.lookup_cons]
        by_cases hjx : j = x.2
        · subst hjx; simp
        · have : (j == x.2) = false := by simpa using hjx
          simp only [this]
          rcases List.mem_append.mp hj with hj | hj
          · exact h j hj
          · simp at hj; exact absurd hj hjx)
    simp only [List.foldl_cons]
    exact this i (by simpa [List.append_assoc] using hi)

/-- (S36) [class.union.anon]/1: the anonymous union variable semantic analysis declares, at namespace scope, in a
block, static or not, is the variable of the key `anon(cls)` of its union, and each member's name is bound, by
the event that declares it, to that variable, with static storage duration exactly when it has it. -/
theorem elabAnon_spec (env : Elab.Env) (d : VarDecl) (g : Bool) (env' : Elab.Env) (id : VarId)
    (inits : List (List Nat × TExpr)) (h : Elab.elabAnon env d g = .ok (env', id, inits)) :
    ∃ u : Elab.ClassInfo, (match d.ty with | .classT uid => env.cls? uid | _ => none) = some u ∧
      env'.vars.get? id = some (.anon u.id) ∧
      ∀ i ∈ (u.members.zipIdx.zip d.anonIds).map (·.2), ∃ v, env'.entity i = some v ∧ v.var = some id ∧ v.global = g := by
  unfold Elab.elabAnon at h
  simp only [bind, Except.bind] at h
  split at h
  · rename_i u hu
    refine ⟨u, hu, ?_⟩
    split at h
    · cases h
    simp only [pure, Except.pure, Except.ok.injEq, Prod.mk.injEq] at h
    obtain ⟨rfl, rfl, rfl⟩ := h
    refine ⟨?_, ?_⟩
    · rw [bindAnon_vars]
      exact vars_declare_get env.vars (.anon u.id)
    · intro i hi
      exact foldl_bindAnon u _ g _ _ [] (by simp) i (by simpa using hi)
  · simp [Elab.err] at h

end EntitiesProps
