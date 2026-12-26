import Cxx.Sema.Events
/-! Entities with IDs (MODEL.md 3; DESIGN.md, "Entities"): so far the functions. A function is an
entry of one table, indexed by `FunId`, whose entries are the keys of the schema's `Fun` node
(`schema/events.schema`). Semantic analysis decides a declaration's function from its key before
it stores the ID anywhere (invariant E1): the entry whose key the declaration has, or else a new
entry. Entries are never changed or merged afterwards, so an ID, once given, names one function
for good. Mirrored by `src/lang/entities.h`. `Formal/Entities.lean` proves that the declarations
of one function get one ID and that IDs stay valid as the table grows. -/
namespace Cxx.Lookup

/-- [basic.scope.scope]/3: two non-static member functions, both implicit object member functions,
have corresponding object parameters when exactly one has no ref-qualifier and their object
parameters, `cv X&` or `cv X&&`, are the same after removing references, or the object parameters
are the same: when their cv-qualifiers are the same and their ref-qualifiers are, or one has none. -/
def objectCorresponds (c c' : Bool) (q q' : RefQual) : Bool :=
  c == c' && (q == q' || q.isNone || q'.isNone)

/-- Whether a declaration with key `b` declares the function whose key is `a`: they correspond
([basic.scope.scope]/4: the same name, or both constructors, or both destructors, of the same
non-object-parameter-type-list, and if both are non-static members with corresponding object
parameters, /3) and have the same target scope, the class or the namespace ([basic.link]/8);
or both declare the name with C language linkage, whatever their types and namespaces ([dcl.link]/7;
their types must then be the same, [basic.link]/11, which the caller checks). -/
def Fun.same : Fun → Fun → Bool
  | .free n ps c ns, .free n' ps' c' ns' => n == n' && ((ps == ps' && ns == ns') || (c && c'))
  | .method k n ps c q s m, .method k' n' ps' c' q' s' m' =>
    k == k' && n == n' && ps == ps' && m == m' && (s || s' || objectCorresponds c c' q q')
  | .ctor k ps, .ctor k' ps' => k == k' && ps == ps'
  | .dtor k, .dtor k' => k == k'
  | _, _ => false

/-- The table of functions, indexed by `FunId`. -/
abbrev Funs := Array Fun

/-- The function a declaration with key `k` declares, and the table after it: the first entry whose
key it has ([basic.link]/8), or else a new entry at the end. -/
def Funs.declare (t : Funs) (k : Fun) : Funs × FunId :=
  match t.findIdx? (·.same k) with
  | some i => (t, ⟨i⟩)
  | none => (t.push k, ⟨t.size⟩)

/-- The key of function `f`. -/
def Funs.get? (t : Funs) (f : FunId) : Option Fun := t[f.val]?

/-- The class a function is a member of, if it is one. -/
def Fun.cls? : Fun → Option ClassId
  | .method k .. | .ctor k _ | .dtor k => some k
  | .free .. => none

/-- [except.spec]/1, /4, /8: whether a function of the subset, which has no noexcept-specifier, has a
non-throwing exception specification: a destructor does, every one in the subset (/8: none of the
destructors of its potentially constructed subobjects is potentially-throwing, by induction); every
other function is potentially-throwing (/4). [I] The implicitly-declared constructors and assignment
operators whose invocations are all non-throwing are non-throwing by /7 and /9 (MODEL.md 14): none of
them invokes anything an exception can leave, so recording them as potentially-throwing changes no
execution. -/
def Fun.nonThrowing : Fun → Bool
  | .dtor _ => true
  | _ => false

/-- The table in its text form, one function a line after its ID, as both implementations print it
(`tests/run/events.sh`). -/
def Funs.print (t : Funs) : String :=
  String.join (t.toList.zipIdx.map fun (f, i) => s!"fun {i} " ++ f.print ++ "\n")

end Cxx.Lookup
