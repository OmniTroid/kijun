import Cxx.Sema.Sequencing
/-! The match of handlers (MODEL.md 14; `Catch.matchConv` and `Catch.select` in `Cxx/Sema/Except.lean`)
and the policy of unwinding before `std::terminate` (`TerminateUnwind` in `Cxx/Policy.lean`).

- `matchConv_same`, `matchConv_ref_same`: a handler of the exception object's type, or of a reference to
  it, const or not, matches by `.same` ([except.handle]/3, the first bullet: the top-level cv-qualifiers,
  which `Ty` does not carry at the top, are ignored).
- `matchConv_base`, `matchConv_ptrBase`: a match through a base class, of a class or of a pointer, needs
  the base class in the table of the exception object's class, the unambiguous public ones, with the
  path the conversion uses.
- `matchConv_nonconst_ref`: a handler of reference to a pointer that is not const matches only an
  exception object of the referenced type (the third bullet is for `cv T` and `const T&`; the catalogue
  entry `catch-pointer-reference`).
- `matchConv_perm`, `select_perm`: the result does not depend on the order of the tables' lists of base
  classes, only on the base classes in them.
- `handles_any`: `...` matches every exception ([except.handle]/5).
- `default_uncaught`, `default_own`, `program_unwindUncaught_default`, `program_nothrow_default`: the
  policy's default reproduces the probes of Clang and GCC on the Itanium C++ ABI: when no handler is
  found the stack is not unwound (no destructor's output before `std::abort`), and when the search
  leaves a destructor's body, the objects of the functions it called are destroyed and its own are not
  (MODEL.md 14).
- `doneAt_none`, `doneAt_step`, `memberDone_anon`, `constInit_done`: the steps that record the subobjects
  known to be initialized ([except.ctor]/3, `TExpr.done`) are added only for types with a destructor to run,
  at the subobject's own path, never for an anonymous union member, and they leave constant initialization
  as it is. -/
namespace Cxx.Catch
open Cxx.Lookup (ClassId)

theorem matchConv_same (tables : ClassId → Option ExcClass) (e : Ty) (h : ∀ c t rv, e ≠ .ref c t rv) :
    matchConv tables e e = some .same := by
  cases e with
  | ref c t rv => exact absurd rfl (h c t rv)
  | _ => simp [matchConv]

theorem matchConv_ref_same (tables : ClassId → Option ExcClass) (c : Bool) (e : Ty) (rv : Bool) :
    matchConv tables (.ref c e rv) e = some .same := by
  simp [matchConv]

theorem handles_any (tables : ClassId → Option ExcClass) (e : Ty) : handles tables none e = some .any := rfl

theorem baseOf_some {tables : ClassId → Option ExcClass} {d b : ClassId} {p : List Nat}
    (h : baseOf tables d b = some p) : ∃ c, tables d = some c ∧ (b, p) ∈ c.bases := by
  unfold baseOf at h
  cases hd : tables d with
  | none => simp [hd] at h
  | some c =>
    simp only [hd, Option.bind_some, Option.map_eq_some_iff] at h
    obtain ⟨x, hx, rfl⟩ := h
    have hb := List.find?_some hx
    have hm := List.mem_of_find?_eq_some hx
    simp only [beq_iff_eq] at hb
    refine ⟨c, rfl, ?_⟩
    have : x = (b, x.2) := by cases x; simp_all
    rw [← this]
    exact hm

theorem matchConv_class (tables : ClassId → Option ExcClass) (b d : ClassId) (hne : b ≠ d) :
    matchConv tables (.classT b) (.classT d) = (baseOf tables d b).map .base := by
  simp [matchConv, hne]

/-- [except.handle]/3, the second bullet: a class handler of a class other than the exception object's
matches only through the table: `b` is an unambiguous public base class of `d`, with the path. -/
theorem matchConv_base {tables : ClassId → Option ExcClass} {b d : ClassId} {k : Conv}
    (h : matchConv tables (.classT b) (.classT d) = some k) (hne : b ≠ d) :
    ∃ p c, k = .base p ∧ tables d = some c ∧ (b, p) ∈ c.bases := by
  rw [matchConv_class tables b d hne, Option.map_eq_some_iff] at h
  obtain ⟨p, hp, rfl⟩ := h
  obtain ⟨c, hc, hm⟩ := baseOf_some hp
  exact ⟨p, c, rfl, hc, hm⟩

/-- A conversion of the pointer thrown to a pointer to a base class: that base class is in the table of
the class pointed to, an unambiguous public one, with the path the conversion uses. -/
theorem matchConv_ptrBase {tables : ClassId → Option ExcClass} {h e : Ty} {d : ClassId} {p : List Nat}
    (hm : matchConv tables h e = some (.ptrBase d p)) : ∃ b c, tables d = some c ∧ (b, p) ∈ c.bases := by
  have : ∃ b, baseOf tables d b = some p := by
    cases h <;> cases e <;> simp only [matchConv] at hm <;> (repeat' split at hm) <;> simp_all <;>
      (obtain ⟨hb, rfl⟩ := hm; exact ⟨_, hb⟩)
  obtain ⟨b, hb⟩ := this
  obtain ⟨c, hc, hm⟩ := baseOf_some hb
  exact ⟨b, c, hc, hm⟩

/-- [except.handle]/3: a handler of type `T&`, `T` a pointer type that is not const, matches only by the
first bullet, an exception object of type `T`. -/
theorem matchConv_nonconst_ref (tables : ClassId → Option ExcClass) (c : Bool) (t e : Ty) (k : Conv)
    (h : matchConv tables (.ref false (.ptr c t) false) e = some k) : k = .same := by
  cases e <;> simp only [matchConv] at h <;> (repeat' split at h) <;> simp_all

theorem nodup_key_uniq {β : Type} : ∀ {l : List (ClassId × β)}, (l.map (·.1)).Nodup →
    ∀ x ∈ l, ∀ y ∈ l, x.1 = y.1 → x = y
  | [], _, x, hx, _, _, _ => by simp at hx
  | z :: r, hn, x, hx, y, hy, hxy => by
    simp only [List.map_cons, List.nodup_cons, List.mem_map] at hn
    simp only [List.mem_cons] at hx hy
    rcases hx with rfl | hx <;> rcases hy with rfl | hy
    · rfl
    · exact absurd ⟨y, hy, hxy.symm⟩ hn.1
    · exact absurd ⟨x, hx, hxy⟩ hn.1
    · exact nodup_key_uniq hn.2 x hx y hy hxy

theorem find?_perm_key {β : Type} {l l' : List (ClassId × β)} (b : ClassId) (hp : l.Perm l')
    (hn : (l.map (·.1)).Nodup) : l.find? (·.1 == b) = l'.find? (·.1 == b) := by
  have uniq := nodup_key_uniq hn
  cases h1 : l.find? (·.1 == b) with
  | none =>
    have hall : ∀ x ∈ l, ¬ (x.1 == b) = true := by simpa using List.find?_eq_none.mp h1
    symm
    apply List.find?_eq_none.mpr
    intro x hx
    exact hall x (hp.mem_iff.mpr hx)
  | some x =>
    have hx := List.mem_of_find?_eq_some h1
    have px := List.find?_some h1
    cases h2 : l'.find? (·.1 == b) with
    | none =>
      have := List.find?_eq_none.mp h2 x (hp.mem_iff.mp hx)
      exact absurd px this
    | some y =>
      have hy := hp.mem_iff.mpr (List.mem_of_find?_eq_some h2)
      have py := List.find?_some h2
      simp only [beq_iff_eq] at px py
      rw [uniq x hx y hy (px.trans py.symm)]

/-- The table of a class in one set of tables is that in the other, up to the order of its list of
base classes, each class once in it. -/
def TabRel : Option ExcClass → Option ExcClass → Prop
  | some a, some b => a.bases.Perm b.bases ∧ (a.bases.map (·.1)).Nodup
  | none, none => True
  | _, _ => False

theorem baseOf_perm (tables tables' : ClassId → Option ExcClass) (h : ∀ d, TabRel (tables d) (tables' d))
    (d b : ClassId) : baseOf tables d b = baseOf tables' d b := by
  have hd := h d
  unfold baseOf
  cases h1 : tables d <;> cases h2 : tables' d <;> rw [h1, h2] at hd <;> simp only [TabRel] at hd
  all_goals first
    | rfl
    | (simp only [Option.bind_some]; rw [find?_perm_key b hd.1 hd.2])

theorem matchConv_congr (tables tables' : ClassId → Option ExcClass)
    (h : ∀ d b, baseOf tables d b = baseOf tables' d b) (hh e : Ty) :
    matchConv tables hh e = matchConv tables' hh e := by
  unfold matchConv
  simp only [h]

theorem matchConv_perm (tables tables' : ClassId → Option ExcClass) (h : ∀ d, TabRel (tables d) (tables' d))
    (hh e : Ty) : matchConv tables hh e = matchConv tables' hh e :=
  matchConv_congr tables tables' (baseOf_perm tables tables' h) hh e

theorem select_perm (tables tables' : ClassId → Option ExcClass) (h : ∀ d, TabRel (tables d) (tables' d))
    (hs : List (Option Ty)) (e : Ty) : select tables hs e = select tables' hs e := by
  unfold select handles
  congr 1
  funext ⟨x, k⟩
  cases x with
  | none => rfl
  | some x => simp only [matchConv_perm tables tables' h x e]

end Cxx.Catch

namespace Cxx

/-- The probes (MODEL.md 14): with Clang's and GCC's binaries, a destructor's output written unbuffered
before `std::abort` shows that no automatic object is destroyed when no handler is found. -/
theorem default_uncaught : Policy.default.terminateUnwind.uncaught = false := rfl

/-- ... and that when the search for a handler leaves a destructor's body, the objects of the functions
it called are destroyed and its own are not. -/
theorem default_own : Policy.default.terminateUnwind.own = false := rfl

/-- The sequencing step records the policy's choice where the machine reads it. -/
theorem program_unwindUncaught_default (prog : Program) :
    (Sequencing.program Policy.default prog).unwindUncaught = false := rfl

theorem program_nothrow_default (prog : Program) (f : TFun)
    (hf : f ∈ (Sequencing.program Policy.default prog).funs)
    (hd : ∃ k, prog.functions.get? f.fn = some (.dtor k)) : f.nothrow = some false := by
  simp only [Sequencing.program, List.mem_map] at hf
  obtain ⟨g, _, rfl⟩ := hf
  obtain ⟨k, hk⟩ := hd
  simp [hk, Lookup.Fun.nonThrowing, TerminateUnwind.own, Policy.default]

end Cxx

namespace Cxx.Elab

/-- [except.ctor]/3: the step that records a subobject as known to be initialized is only for a type with
a destructor to run; for any other type nothing is added to the list of initializations. -/
theorem doneAt_none (env : Env) (path : List Nat) (ty : Ty) (c : Bool) (h : env.needsDestroy ty = false) :
    env.doneAt path ty c = [] := by
  simp [Env.doneAt, h]

/-- ... and it is a `done` step at the subobject's own path. -/
theorem doneAt_step (env : Env) (path : List Nat) (ty : Ty) (c : Bool) (x : List Nat × TExpr)
    (h : x ∈ env.doneAt path ty c) : x = (path, .done ty c) := by
  unfold Env.doneAt at h
  split at h <;> simp_all

/-- No anonymous union member is known to be initialized ([except.ctor]/3: "not an anonymous union
member"). -/
theorem memberDone_anon (env : Env) (ci : ClassInfo) (path : List Nat) (k : Nat) (m : MemberInfo)
    (hm : ci.members[k]? = some m) (ha : m.anon = true) : env.memberDone ci path k = [] := by
  simp [Env.memberDone, hm, ha]

/-- The steps leave constant initialization as it is ([basic.start.static]/2): they are constant. -/
theorem constInit_done (t : Target) (L : Layouts) (consts : Consts) (fuel : Nat) (ty : Ty) (c : Bool) :
    constInit t L consts (fuel + 1) (.done ty c) = true := by
  simp [constInit]

end Cxx.Elab

/-! The exception a failed `dynamic_cast` to a reference type throws ([expr.dynamic.cast]/10,
`Program.badCast`): an exception object of the implementation's `std::bad_cast`, whose class
`finish` puts in `Program.excClasses` (`badCast_thrown`), which matches a handler of type
`std::bad_cast`, by value or by reference (`badCast_matches_self`), and one of type
`std::exception`, an unambiguous public base class by the table (`badCast_matches_base`). -/
namespace Cxx

/-- The throw-expression semantic analysis decides for the failure throws an object of its class, which
`finish` reads among the exceptions the program throws, for the table of the match. -/
theorem badCast_thrown (bc : Lookup.ClassId) (init : TExpr) (n : Nat) :
    Ty.classT bc ∈ (TExpr.throwE (.classT bc) init).throws (n + 1) := by
  simp [TExpr.throws]

namespace Catch
open Cxx.Lookup (ClassId)

/-- A handler of type `std::bad_cast`, `std::bad_cast&` or `const std::bad_cast&` matches it. -/
theorem badCast_matches_self (tables : ClassId → Option ExcClass) (bc : ClassId) (c : Bool) :
    matchConv tables (.classT bc) (.classT bc) = some .same ∧
    matchConv tables (.ref c (.classT bc) false) (.classT bc) = some .same :=
  ⟨matchConv_same tables _ (fun _ _ _ h => by cases h), matchConv_ref_same tables c _ false⟩

/-- A handler of type `std::exception`, `std::exception&` or `const std::exception&` matches it when the
table of `std::bad_cast` lists `std::exception` as an unambiguous public base class, as `finish` writes it
for a class with one public subobject of it ([class.member.lookup]/10, [except.handle]/3): through its
base class subobject. -/
theorem badCast_matches_base (tables : ClassId → Option ExcClass) (bc ex : ClassId) (c : Bool)
    (e : ExcClass) (p : List Nat) (hne : ex ≠ bc) (ht : tables bc = some e)
    (hb : e.bases.find? (·.1 == ex) = some (ex, p)) :
    matchConv tables (.classT ex) (.classT bc) = some (.base p) ∧
    matchConv tables (.ref c (.classT ex) false) (.classT bc) = some (.base p) := by
  have hbase : baseOf tables bc ex = some p := by simp [baseOf, ht, hb]
  have hne' : (Ty.classT ex == Ty.classT bc) = false := by simp [hne]
  constructor
  · rw [matchConv_class tables ex bc hne, hbase]; rfl
  · simp only [matchConv, hne']
    simp [hbase]

end Catch
end Cxx
