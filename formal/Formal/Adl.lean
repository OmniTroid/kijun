import Formal.Lookup
import Cxx.Sema.Elab
/-! Argument-dependent lookup ([basic.lookup.argdep]; `Cxx/Sema/Adl.lean`, the call in
`Cxx/Sema/Elab.lean`).

- `found_mem`, `found_order`: what it finds does not depend on the order of the associated
  namespaces, and `namespaces_order`: those do not depend on the order of the arguments.
- `namespaces_no_inline`: with no inline namespace, the associated namespaces are S24's, the
  innermost enclosing namespaces of the associated entities (S25: and the elements of their inline
  namespace sets, [basic.lookup.argdep]/4).
- `fnsIn_sub`: the search of a namespace scope for argument-dependent lookup finds no declaration
  that the ordinary search of that scope, when it finds a function there, does not; since S26 both
  replace the scope's using-declarators by the declarations they name, given that each declaration has
  one kind whichever event finds it (`OneKind`).
- `candidates_ordinary`: so when every associated namespace is the one in whose scope ordinary
  lookup found the functions (in a program without namespace-definitions, every associated
  namespace is the global one, and ordinary lookup of a function that is not a member finds it in
  the global scope), the candidates of the call are ordinary lookup's: argument-dependent lookup
  adds none, as the subset had it before namespaces (MODEL.md 14). -/
namespace AdlProps
open Cxx Cxx.Lookup Cxx.Query

theorem found_mem (search : ScopeId → List Nat) (nss : List ScopeId) (x : Nat) :
    x ∈ Adl.found search nss ↔ ∃ s ∈ nss, x ∈ search s := by
  simp [Adl.found]

/-- The declarations argument-dependent lookup finds do not depend on the order of the associated
namespaces. -/
theorem found_order (search : ScopeId → List Nat) (a b : List ScopeId) (h : ∀ s, s ∈ a ↔ s ∈ b) (x : Nat) :
    x ∈ Adl.found search a ↔ x ∈ Adl.found search b := by
  rw [found_mem, found_mem]
  exact ⟨fun ⟨s, hs, hx⟩ => ⟨s, (h s).1 hs, hx⟩, fun ⟨s, hs, hx⟩ => ⟨s, (h s).2 hs, hx⟩⟩

theorem mem_dedup {α : Type} [DecidableEq α] (l : List α) (x : α) : x ∈ Adl.dedup l ↔ x ∈ l := by
  induction l with
  | nil => simp [Adl.dedup]
  | cons y ys ih =>
    simp only [Adl.dedup, List.mem_cons, List.mem_filter, ih]
    by_cases hxy : x = y <;> simp [hxy]

/-- The associated namespaces do not depend on the order of the arguments. -/
theorem namespaces_order (tb : Adl.Tables) (a b : List Ty) (h : ∀ t, t ∈ a ↔ t ∈ b) (s : ScopeId) :
    s ∈ Adl.namespaces tb a ↔ s ∈ Adl.namespaces tb b := by
  simp only [Adl.namespaces, mem_dedup, List.mem_flatMap, List.mem_map]
  constructor
  · rintro ⟨x, ⟨e, ⟨t, ht, he⟩, rfl⟩, hs⟩; exact ⟨_, ⟨e, ⟨t, (h t).1 ht, he⟩, rfl⟩, hs⟩
  · rintro ⟨x, ⟨e, ⟨t, ht, he⟩, rfl⟩, hs⟩; exact ⟨_, ⟨e, ⟨t, (h t).2 ht, he⟩, rfl⟩, hs⟩

/-- Without inline namespaces a namespace is its own innermost enclosing non-inline namespace. -/
theorem nonInline_none (tb : Adl.Tables) (h : ∀ s, tb.inlineParent s = none) : ∀ fuel s, Adl.nonInline tb fuel s = s := by
  intro fuel
  induction fuel with
  | zero => intro s; rfl
  | succ k _ => intro s; simp [Adl.nonInline, h]

/-- And its inline namespace set is empty: `inlineSet` gives what it started with. -/
theorem inlineSet_none (tb : Adl.Tables) (h : ∀ s, tb.inlines s = []) : ∀ fuel todo acc, Adl.inlineSet tb fuel todo acc = acc := by
  intro fuel
  induction fuel with
  | zero => intro todo acc; rfl
  | succ k ih =>
    intro todo acc
    cases todo with
    | nil => rfl
    | cons x xs => simp only [Adl.inlineSet, h, List.foldl_nil, List.append_nil]; exact ih _ _

theorem dedup_nodup {α : Type} [DecidableEq α] : ∀ l : List α, (Adl.dedup l).Nodup := by
  intro l
  induction l with
  | nil => exact List.nodup_nil
  | cons x xs ih =>
    simp only [Adl.dedup]
    exact List.nodup_cons.mpr ⟨by simp, ih.filter _⟩

theorem dedup_of_nodup {α : Type} [DecidableEq α] : ∀ l : List α, l.Nodup → Adl.dedup l = l := by
  intro l
  induction l with
  | nil => intro _; rfl
  | cons x xs ih =>
    intro h
    obtain ⟨hx, hxs⟩ := List.nodup_cons.mp h
    simp only [Adl.dedup, ih hxs]
    congr 1
    exact List.filter_eq_self.mpr fun y hy => by simp; intro e; subst e; exact hx hy

/-- With no inline namespace ([basic.lookup.argdep]/4), the associated namespaces are S24's: the
innermost enclosing namespaces of the associated entities, each once. -/
theorem namespaces_no_inline (tb : Adl.Tables) (h1 : ∀ s, tb.inlineParent s = none) (h2 : ∀ s, tb.inlines s = [])
    (args : List Ty) : Adl.namespaces tb args = Adl.dedup ((args.flatMap (Adl.entities tb)).map (·.ns tb)) := by
  simp only [Adl.namespaces, nonInline_none tb h1, inlineSet_none tb h2]
  rw [List.flatMap_singleton', dedup_of_nodup _ (dedup_nodup _)]

theorem mem_dedupIds : ∀ (l : List EventId) (x : EventId), x ∈ dedupIds l ↔ x ∈ l
  | [], _ => by simp [dedupIds]
  | y :: ys, x => by
    simp only [dedupIds, List.mem_cons, List.mem_filter, mem_dedupIds ys x, bne_iff_ne, ne_eq]
    by_cases h : x = y
    · simp [h]
    · simp [h]

/-- The declarations among the events that answer a search's read, a using-declarator's replaced by the
declaration it names ([basic.lookup.general]/3), each with its kind, before repeated ones are removed. -/
def searched (evs : Log) : List (EventId × Lookup.Kind) :=
  evs.filterMap fun p => match p.2 with
    | .decl _ _ k => if Want.all.ok k then some (p.1, k) else none
    | .usingDecl _ _ k t => if true && Want.all.ok k then some (t, k) else none
    | _ => none

/-- Every declaration has one kind, whichever event finds it: its own, or a using-declarator's that names
it, which records its kind (`Parse.usingDeclaration`). -/
def OneKind (evs : Log) : Prop := ∀ a ∈ searched evs, ∀ b ∈ searched evs, a.1 = b.1 → a.2 = b.2

/-- The search argument-dependent lookup makes of a scope finds only declarations that are not of
types; when the ordinary search of that scope finds a declaration that is not a type there, its
lookup set has every one of them, the declarations using-declarators there name included. -/
theorem fnsIn_sub (evs : Log) (f : Found) (h : declOf evs .all = some f) (hk : f.kind.isType = false)
    (hone : OneKind evs) (i : EventId)
    (hi : i ∈ dedupIds (evs.filterMap fun p => match p.2 with
      | .decl _ _ .nonType => some p.1
      | .usingDecl _ _ .nonType t => some t
      | _ => none)) :
    i ∈ f.decls := by
  rw [mem_dedupIds] at hi
  obtain ⟨⟨j, e⟩, hp, hpi⟩ := List.mem_filterMap.mp hi
  have hmem : (i, Lookup.Kind.nonType) ∈ searched evs := by
    apply List.mem_filterMap.mpr
    refine ⟨(j, e), hp, ?_⟩
    cases e <;> simp at hpi
    · rename_i sc nm k
      cases k <;> simp at hpi
      subst hpi
      simp [Want.ok]
    · rename_i sc nm k t
      cases k <;> simp at hpi
      subst hpi
      simp [Want.ok]
  obtain ⟨y, hy, hyi⟩ := LookupProps.dedupDecls_covers _ _ hmem
  have hyk : y.2 = .nonType := hone y (LookupProps.dedupDecls_sub _ _ hy) _ hmem hyi
  have hyd : y ∈ declsOf evs .all true := hy
  unfold declOf at h
  simp only at h
  have hany : ((declsOf evs .all true).any fun x => !x.2.isType) = true :=
    List.any_eq_true.mpr ⟨y, hyd, by rw [hyk]; rfl⟩
  rw [hany] at h
  simp only [↓reduceIte] at h
  generalize hds : (declsOf evs .all true).filter (fun x => !x.2.isType) = ds at h
  have hyds : y ∈ ds := hds ▸ List.mem_filter.mpr ⟨hyd, by rw [hyk]; rfl⟩
  cases ds with
  | nil => simp at hyds
  | cons x rest =>
    obtain ⟨j', k⟩ := x
    simp only [Option.some.injEq] at h
    subst h
    exact List.mem_map.mpr ⟨y, hyds, hyi⟩

/-- The candidates of a call are those of the declarations' functions: adding declarations each of
which is among them already adds none. -/
theorem candidates_union (funs : List (String × Elab.FunSig)) (o a : List Nat) (h : ∀ x ∈ a, x ∈ o) :
    Elab.callCandidates funs (o ++ a) = Elab.callCandidates funs o := by
  unfold Elab.callCandidates
  congr 1
  apply List.filter_congr
  intro p _
  apply Bool.eq_iff_iff.mpr
  simp only [List.any_eq_true, List.contains_eq_mem, List.mem_append, decide_eq_true_eq]
  constructor
  · rintro ⟨x, hx, hx' | hx'⟩
    · exact ⟨x, hx, hx'⟩
    · exact ⟨x, hx, h x hx'⟩
  · rintro ⟨x, hx, hx'⟩; exact ⟨x, hx, .inl hx'⟩

/-- The search of a scope for argument-dependent lookup at point `p` finds the declarations of the
name there that are not of types. -/
theorem fnsIn_decls (log : Log) (p : Nat) (s : ScopeId) (n : String) :
    (classifyAt log p [] (.fnsIn s) n).decls = dedupIds ((answer (upTo log p) (.names s n)).filterMap fun q =>
      match q.2 with
      | .decl _ _ .nonType => some q.1
      | .usingDecl _ _ .nonType t => some t
      | _ => none) := by
  simp only [classifyAt, classify, Ctx.qctx, State.at, classifyQ, ask, bind, Query.bind, pure, run, State.answer]
  generalize dedupIds _ = ds
  cases ds <;> rfl

/-- [I] of MODEL.md 14 as a theorem: when ordinary lookup found the functions of the call in the
scope `s` (its lookup set is the search of `s`, of declarations that are not types) and every
associated namespace is the one of scope `s`, argument-dependent lookup, which searches `s` from the
same point, adds no candidate: the candidates are ordinary lookup's. -/
theorem candidates_ordinary (funs : List (String × Elab.FunSig)) (log : Log) (p : Nat) (s : ScopeId)
    (n : String) (f : Found) (h : declOf (answer (upTo log p) (.names s n)) .all = some f)
    (hk : f.kind.isType = false) (hone : OneKind (answer (upTo log p) (.names s n)))
    (nss : List ScopeId) (hs : ∀ t ∈ nss, t = s) :
    Elab.callCandidates funs (f.decls.map (·.val) ++
      Adl.found (fun sc => (classifyAt log p [] (.fnsIn sc) n).decls.map (·.val)) nss) =
    Elab.callCandidates funs (f.decls.map (·.val)) := by
  apply candidates_union
  intro x hx
  obtain ⟨t, ht, hxt⟩ := (found_mem _ _ _).mp hx
  rw [hs t ht] at hxt
  obtain ⟨i, hi, rfl⟩ := List.mem_map.mp hxt
  refine List.mem_map.mpr ⟨i, ?_, rfl⟩
  rw [fnsIn_decls] at hi
  exact fnsIn_sub _ f h hk hone i hi

end AdlProps
