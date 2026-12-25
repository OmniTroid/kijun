/-! The one table whose identity is equality of keys (DESIGN.md, "Storage: one schema, typed IDs"),
of which every `table` of `schema/events.schema` is an instance (the generated `Events.lean`): its
entries are keys, indexed from 0 in the order they were added; a declaration with a key gets the
entry whose key equals it, or else a new entry at the end. Entries are never changed or removed, so
an index, once given, names one entry for good. `Formal/Entities.lean` proves this once for all
tables. Mirrored by the table structs `build/schemagen` writes into `src/lang/events.h`. -/
namespace Cxx.Table

/-- The entry key `k` declares, as an index, and the table after it: the first entry whose key is
`k`, or else a new entry at the end. -/
def declare {κ : Type} [DecidableEq κ] (t : Array κ) (k : κ) : Array κ × Nat :=
  match t.findIdx? (· == k) with
  | some i => (t, i)
  | none => (t.push k, t.size)

/-- The entry whose key is `k`, as an index, if there is one: the entry `declare` gives without adding
one (`find?_declare` in `Formal/Entities.lean`). -/
def find? {κ : Type} [DecidableEq κ] (t : Array κ) (k : κ) : Option Nat := t.findIdx? (· == k)

/-- The table in its text form, one entry a line: `label`, its index, and its key. -/
def print {κ : Type} (label : String) (f : κ → String) (t : Array κ) : String :=
  String.join (t.toList.zipIdx.map fun (k, i) => s!"{label} {i} " ++ f k ++ "\n")

end Cxx.Table
