import Formal.Overload
import Cxx.Sema.Elab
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
  entries. -/
namespace EntitiesProps
open Cxx Cxx.Lookup

theorem same_refl (k : Fun) : k.same k = true := by
  cases k <;> simp [Fun.same, objectCorresponds]

theorem objectCorresponds_symm (c c' : Bool) (q q' : RefQual) :
    objectCorresponds c c' q q' = objectCorresponds c' c q' q := by
  cases c <;> cases c' <;> rcases q with _ | ⟨_ | _⟩ <;> rcases q' with _ | ⟨_ | _⟩ <;> rfl

theorem same_symm (a b : Fun) : a.same b = b.same a := by
  cases a <;> cases b <;> simp only [Fun.same]
  case free.free n ps c n' ps' c' =>
    rw [Bool.beq_comm (a := n), Bool.beq_comm (a := ps), Bool.and_comm c]
  case method.method k n ps c q s m k' n' ps' c' q' s' m' =>
    rw [objectCorresponds_symm c c' q q', Bool.beq_comm (a := k), Bool.beq_comm (a := n),
      Bool.beq_comm (a := ps), Bool.beq_comm (a := m), Bool.or_comm s]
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

end EntitiesProps
