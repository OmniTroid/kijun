/-! The query interface (DESIGN.md, "Query reuse"; MODEL.md 5). A query consults the translation
state only through reads: it is a tree whose nodes are reads, each continuing with the answer. So
running it records exactly what it read (`trace`), and a later state that answers each of those
reads the same gives the same result (Lemma Q1, `Formal/Reuse.lean`). Name lookup is the first
query written this way (`Sema/Lookup.lean`). -/
namespace Cxx.Query

/-- A query that consults the state only through reads `r : R` answered in `V`. -/
inductive Query (R V β : Type) where
  | ret : β → Query R V β
  | read : R → (V → Query R V β) → Query R V β

variable {R V : Type}

def Query.bind {α β : Type} : Query R V α → (α → Query R V β) → Query R V β
  | .ret a, f => f a
  | .read r k, f => .read r fun v => (k v).bind f

instance : Monad (Query R V) where
  pure := .ret
  bind := Query.bind

/-- The read `r`, as a query that returns its answer. -/
def ask (r : R) : Query R V V := .read r .ret

/-- The answer of the query in a state that answers each read `r` with `s r`. -/
def run {β : Type} (s : R → V) : Query R V β → β
  | .ret b => b
  | .read r k => run s (k (s r))

/-- The reads performed in state `s`, with their answers, in order. -/
def trace {β : Type} (s : R → V) : Query R V β → List (R × V)
  | .ret _ => []
  | .read r k => (r, s r) :: trace s (k (s r))

/-- A query's answer together with what it read. -/
def runTraced {β : Type} (s : R → V) (q : Query R V β) : β × List R :=
  (run s q, (trace s q).map (·.1))

end Cxx.Query
