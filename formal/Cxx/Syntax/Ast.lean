import Cxx.Lex.Token
import Cxx.Ids
/-! Abstract syntax of the subset the reference covers so far: fundamental types,
pointers and arrays; expressions; statements; functions and variables. -/
namespace Cxx

/-! ### Rejections of what the subset does not model

A translation either succeeds or fails with a message. A program the subset does not cover is not
thereby ill-formed: every rejection of a construct the reference does not model yet says so with
the phrase `notYetPhrase`, and the drivers report it as the outcome `not in the reference yet`,
never as `ill-formed` (MODEL.md section 14). -/

def notYetPhrase : String := "not in the reference yet"

/-- Whether a failure rejects something the reference does not model yet, rather than an
ill-formed program. -/
def isNotYet (e : String) : Bool := (e.splitOn notYetPhrase).length > 1

/-- Fundamental types, [basic.fundamental]. -/
inductive Basic where
  | void | bool | char | schar | uchar | short | ushort | int | uint | long | ulong | llong | ullong
  | wchar | char8 | char16 | char32 | float | double | longDouble | nullptrT
  deriving BEq, Repr, DecidableEq

/-- Types. A `const` qualification is carried where it can appear. -/
inductive Ty where
  | basic : Basic → Ty
  /-- Pointer to a possibly const-qualified type. -/
  | ptr : Bool → Ty → Ty
  /-- Array of `n` possibly const-qualified elements. -/
  | array : Bool → Ty → Nat → Ty
  /-- Reference to a possibly const-qualified type, [dcl.ref]: an lvalue reference, or with `true` last an rvalue
  reference ([dcl.ref]/2: "Lvalue references and rvalue references are distinct types"; S90, MODEL.md 4's [D]). -/
  | ref : Bool → Ty → Bool → Ty
  /-- An enumeration, an entity with an ID ([dcl.enum]/5, MODEL.md 3). -/
  | enumT : Lookup.EnumId → Ty
  /-- A class, an entity with an ID ([class.pre]/1, MODEL.md 3). -/
  | classT : Lookup.ClassId → Ty
  /-- Pointer to a data member of a class, of a possibly const-qualified type ([dcl.mptr]). -/
  | memPtr : Lookup.ClassId → Bool → Ty → Ty
  /-- A function type ([dcl.fct]/1): its return type, its parameter-type-list after [dcl.fct]/5's adjustments, and whether its
  language linkage is C's (`true`) rather than C++'s ([dcl.link]/1: "Two function types with different language linkages are
  distinct types even if they are otherwise identical"; S92, MODEL.md 4's [D]), and (S93) whether its return type is
  const-qualified (the last field: [dcl.fct]/1, "cv-qualifiers are a significant component in function return types", so
  `const int()` and `int()` are distinct types, MODEL.md 4's S93 [D]). The subset's function types have no cv-qualifier-seq,
  ref-qualifier, exception specification or ellipsis (those stop). -/
  | func : Ty → List Ty → Bool → Bool → Ty
  deriving Repr

mutual
/-- Type identity as a structural comparison, written out (rather than derived, which would be
opaque) so that `Ty.beq_iff` can show it is equality. -/
def Ty.beq : Ty → Ty → Bool
  | .basic a, .basic b => decide (a = b)
  | .ptr c t, .ptr c' t' => c == c' && Ty.beq t t'
  | .array c t n, .array c' t' n' => c == c' && Ty.beq t t' && n == n'
  | .ref c t rv, .ref c' t' rv' => c == c' && Ty.beq t t' && rv == rv'
  | .enumT e, .enumT e' => e == e'
  | .classT k, .classT k' => k == k'
  | .memPtr k c t, .memPtr k' c' t' => k == k' && c == c' && Ty.beq t t'
  | .func r ps cl rc, .func r' ps' cl' rc' => Ty.beq r r' && Ty.beqList ps ps' && cl == cl' && rc == rc'
  | _, _ => false
def Ty.beqList : List Ty → List Ty → Bool
  | [], [] => true
  | t :: ts, t' :: ts' => Ty.beq t t' && Ty.beqList ts ts'
  | _, _ => false
end

instance : BEq Ty := ⟨Ty.beq⟩

/-- S93, [dcl.fct]/5: "any parameter of type 'array of T' or of function type T is adjusted to be 'pointer to T'"; every
other type unchanged. An array's const is its elements' ([basic.type.qualifier]/3), which the pointer points to; a function
type has no cv-qualification ([dcl.fct]/12). -/
def Ty.adjustParam : Ty → Ty
  | .array c e _ => .ptr c e
  | f@(.func ..) => .ptr false f
  | t => t

mutual
theorem Ty.beq_iff : ∀ a b : Ty, Ty.beq a b = true ↔ a = b
  | .basic a, .basic b => by simp [Ty.beq]
  | .ptr c t, .ptr c' t' => by simp [Ty.beq, Ty.beq_iff t t']
  | .array c t n, .array c' t' n' => by simp [Ty.beq, Ty.beq_iff t t', and_assoc]
  | .ref c t rv, .ref c' t' rv' => by simp [Ty.beq, Ty.beq_iff t t', and_assoc]
  | .enumT e, .enumT e' => by simp [Ty.beq]
  | .classT k, .classT k' => by simp [Ty.beq]
  | .memPtr k c t, .memPtr k' c' t' => by simp [Ty.beq, Ty.beq_iff t t', and_assoc]
  | .func r ps cl rc, .func r' ps' cl' rc' => by simp [Ty.beq, Ty.beq_iff r r', Ty.beqList_iff ps ps', and_assoc]
  | .basic _, .ptr ..
  | .basic _, .array ..
  | .basic _, .ref ..
  | .basic _, .enumT _
  | .basic _, .classT _
  | .basic _, .memPtr ..
  | .basic _, .func ..
  | .ptr .., .basic _
  | .ptr .., .array ..
  | .ptr .., .ref ..
  | .ptr .., .enumT _
  | .ptr .., .classT _
  | .ptr .., .memPtr ..
  | .ptr .., .func ..
  | .array .., .basic _
  | .array .., .ptr ..
  | .array .., .ref ..
  | .array .., .enumT _
  | .array .., .classT _
  | .array .., .memPtr ..
  | .array .., .func ..
  | .ref .., .basic _
  | .ref .., .ptr ..
  | .ref .., .array ..
  | .ref .., .enumT _
  | .ref .., .classT _
  | .ref .., .memPtr ..
  | .ref .., .func ..
  | .enumT _, .basic _
  | .enumT _, .ptr ..
  | .enumT _, .array ..
  | .enumT _, .ref ..
  | .enumT _, .classT _
  | .enumT _, .memPtr ..
  | .enumT _, .func ..
  | .classT _, .basic _
  | .classT _, .ptr ..
  | .classT _, .array ..
  | .classT _, .ref ..
  | .classT _, .enumT _
  | .classT _, .memPtr ..
  | .classT _, .func ..
  | .memPtr .., .basic _
  | .memPtr .., .ptr ..
  | .memPtr .., .array ..
  | .memPtr .., .ref ..
  | .memPtr .., .enumT _
  | .memPtr .., .classT _
  | .memPtr .., .func ..
  | .func .., .basic _
  | .func .., .ptr ..
  | .func .., .array ..
  | .func .., .ref ..
  | .func .., .enumT _
  | .func .., .classT _
  | .func .., .memPtr .. => by simp [Ty.beq]
theorem Ty.beqList_iff : ∀ a b : List Ty, Ty.beqList a b = true ↔ a = b
  | [], [] => by simp [Ty.beqList]
  | t :: ts, t' :: ts' => by simp [Ty.beqList, Ty.beq_iff t t', Ty.beqList_iff ts ts']
  | [], _ :: _ | _ :: _, [] => by simp [Ty.beqList]
end

instance : LawfulBEq Ty where
  eq_of_beq h := (Ty.beq_iff _ _).1 h
  rfl := (Ty.beq_iff _ _).2 rfl

/-- Access to a member, [class.access]. -/
inductive Access where
  | pub | prot | priv
  deriving DecidableEq, Repr

/-- What the parser's name lookup answered for a name ([basic.lookup], `Lookup.classify`;
MODEL.md 14): the declarations it found, by the IDs of their events in the log, latest first (the
lookup set, [basic.lookup.general]/3), and, for a member found by a search in the scope of a class,
the naming class ([class.access.base]/5); `parent` for a declaration found by the innermost lookup
in the parent scope of a guarded scope ([basic.scope.block]/2). Empty if lookup found nothing.
Semantic analysis binds the name to these declarations. `qualified` for the terminal name of a
qualified-id whose nested-name-specifier designates a namespace, found by qualified lookup in it
([namespace.qual]/1), and `paren` for an unqualified-id in parentheses: neither is the
unqualified-id of a postfix-expression that argument-dependent lookup applies to
([basic.lookup.argdep]/1). -/
structure Ref where
  decls : List Nat := []
  naming : Option Lookup.ClassId := none
  parent : Bool := false
  qualified : Bool := false
  paren : Bool := false
  /-- The point where the name appears, the length of the log there: argument-dependent lookup
  searches the associated namespaces from it ([basic.lookup.argdep]/4, [basic.lookup.general]/3). -/
  point : Nat := 0
  /-- For the lookup of the declarations a new declaration corresponds to (`Lookup.Lookup.innermost`): the
  declarations named by the using-declarators of the innermost scope, which it must not potentially
  conflict with ([namespace.udecl]/10). -/
  via : List Nat := []
  /-- For a member found by a search in the scope of a class, where its lookup set was found
  (`Lookup.Found.homes`): each class in whose scope it was found, with the declarations a member
  using-declarator of that class names and the access of that using-declarator, which access control is
  applied to ([class.access.general]/4). -/
  homes : List (Lookup.ClassId × List (Nat × Access)) := []
  deriving BEq, Repr

/-- The notation of an explicit type conversion: C-style ([expr.cast]), functional ([expr.type.conv]),
`static_cast` ([expr.static.cast]) or `dynamic_cast` ([expr.dynamic.cast]). -/
inductive CastKind where
  | cstyle | functional | static | dynamic
  /-- `const_cast` ([expr.const.cast]). -/
  | const
  deriving DecidableEq, Repr

mutual
/-- Expressions, as parsed ([expr]). -/
inductive Expr where
  | int : Lex.IntLit → Expr
  | float : Lex.FloatLit → Expr
  | char : Lex.CharLit → Expr
  | string : Lex.StrLit → Expr
  | bool : Bool → Expr
  | nullptr : Expr
  /-- An unqualified-id, with the declarations its lookup found ([expr.prim.id.unqual]). -/
  | ident : String → Ref → Expr
  /-- `E::name`, a qualified-id naming an enumerator of the enumeration `E` (its id), whose
  nested-name-specifier the parser has resolved ([expr.prim.id.qual], [basic.lookup.qual]/1). -/
  | qual : Lookup.EnumId → String → Expr
  /-- Prefix operators: `+ - ! ~ * & ++ --`. -/
  | unary : String → Expr → Expr
  /-- Postfix `++` and `--`. -/
  | postfix : String → Expr → Expr
  | binary : String → Expr → Expr → Expr
  /-- `=` and the compound assignment operators. -/
  | assign : String → Expr → Expr → Expr
  | cond : Expr → Expr → Expr → Expr
  | call : Expr → List Expr → Expr
  | index : Expr → Expr → Expr
  | cast : CastKind → Bool → Ty → Expr → Expr
  | sizeofExpr : Expr → Expr
  | sizeofType : Ty → Expr
  | comma : Expr → Expr → Expr
  /-- `E.name` or, with `true`, `E->name` ([expr.ref]). -/
  | member : Expr → String → Bool → Expr
  /-- `alignof ( type-id )`, [expr.alignof]. -/
  | alignofType : Ty → Expr
  /-- `T{...}` and `T()`: explicit type conversion in functional notation whose initializer
  is a braced-init-list or empty parentheses ([expr.type.conv]/2); with the top-level const of `T`, a
  type alias of a const-qualified type. -/
  | braceCast : Bool → Ty → List Init → Expr
  | valueInit : Bool → Ty → Expr
  /-- A braced-init-list where an initializer-clause may stand: an argument, the operand of
  `return`, the right operand of `=` ([dcl.init.list]/1). -/
  | braced : List Init → Expr
  /-- `C::m` with `C` a class: the class, the member's name, and whether the qualified-id is
  parenthesized, so that `&` does not form a pointer to member ([expr.unary.op]/4). -/
  | memberName : Lookup.ClassId → String → Bool → Expr
  /-- The keyword `this`, [expr.prim.this]. -/
  | this : Expr
  /-- `T(e1, e2, ...)` with two or more initializer-clauses: explicit type conversion in
  functional notation, a direct-initialization ([expr.type.conv]/2); with the top-level const of `T`. -/
  | ctorCall : Bool → Ty → List Init → Expr
  /-- `E.C::name` or, with `true`, `E->C::name`: class member access by a qualified-id whose
  nested-name-specifier designates the class `C` ([expr.ref], [class.access.base]/5). -/
  | memberQ : Expr → Lookup.ClassId → String → Bool → Expr
  /-- S61: a class member access whose id-expression denotes a destructor ([expr.prim.id.dtor]/1): `E.~T`, `E.N::~T`, with
  `true` `E->~T`, `E->N::~T`, or the qualified-id `N::~T` in a member function, `(*this).N::~T` ([expr.prim.id.general]/2,
  `this` as the object expression). The type the nested-name-specifier `N` nominates, if any; the type-name `T` after `~`;
  the type the lookups of `T` the parser can make found ([basic.lookup.qual.general]/4: types only, `none` where it finds
  nothing or is ambiguous); and whether `T` is a member-qualified name, also looked up in the object expression's type by
  semantic analysis at its point (/4's first and third bullets). -/
  | dtorName : Expr → Bool → Option Ty → String → Option Ty → Bool → Expr
  /-- throw-expression ([expr.throw]): `throw` with its operand, an assignment-expression, or without
  one, which rethrows the currently handled exception (/3). -/
  | throw : Option Expr → Expr
  /-- `typeid ( type-id )` ([expr.typeid]/6): the type. -/
  | typeidType : Ty → Expr
  /-- `typeid ( expression )` ([expr.typeid]/3 to /5): the operand, its parentheses dropped, so a
  possibly-parenthesized `*e` (/3) is `.unary "*" e`. -/
  | typeidExpr : Expr → Expr
  /-- S62: a new-expression ([expr.new]/1): whether `::` precedes `new` (/13, /28: the allocation and deallocation functions
  then searched for in the global scope only); the expressions of its new-placement, if it has one (/19: a placement
  new-expression); the allocated type, of the new-type-id or of the parenthesized nofun-type-id, with its top-level const
  (/1's note: the object created has a cv-qualified type); its new-initializer, if any: a parenthesized expression-list
  (`true`, possibly empty, held as a list) or a braced-init-list (/24: direct-initialization); and the point where it
  appears, the length of the log there, from which the allocation and deallocation functions are searched for
  ([basic.lookup.general]/2, as `Ref.point`). -/
  | newE : Bool → Option (List Expr) → Bool → Ty → Option Init → Bool → Nat → Expr
  /-- S63: a single-object delete expression ([expr.delete]/1): whether `::` precedes `delete` (/8: the deallocation function
  then searched for in the global scope only), the operand (a cast-expression), and the point where it appears, the length of
  the log there, from which the deallocation functions are searched for ([basic.lookup.general]/2, as `newE`'s). -/
  | deleteE : Bool → Expr → Nat → Expr
  /-- S64: an array new-expression ([expr.new]/1, /11: "the noptr-new-declarator syntax is used or the new-type-id or
  nofun-type-id denotes an array type"): whether `::` precedes `new`, the new-placement's expressions if any, whether the
  elements are const, the element type `T` of the allocated type "array of N T" (the later bounds applied, each a
  constant-expression, /6), the first bound (`none`: `[ ]`, an array of unknown bound, /7; the expression of the
  noptr-new-declarator, or the literal of the parenthesized nofun-type-id's first bound), whether it is the bound of the
  parenthesized nofun-type-id (a constant-expression of a type-id, [dcl.array]/1) rather than a noptr-new-declarator's
  expression, the new-initializer as `newE`'s, and the point. -/
  | newArr : Bool → Option (List Expr) → Bool → Ty → Option Expr → Bool → Option Init → Bool → Nat → Expr
  /-- S64: an array delete expression ([expr.delete]/1: `delete [ ] cast-expression`): whether `::` precedes `delete`, the
  operand, and the point, as `deleteE`'s. -/
  | deleteArr : Bool → Expr → Nat → Expr
  /-- S67: an id-expression whose unqualified-id is the operator-function-id of a global allocation or deallocation function
  ([over.oper.general]/1: `operator new`, `operator new[]`, `operator delete`, `operator delete[]`, the name as the
  declarations write it), unqualified or after `::`, and the point where it appears, the length of the log there, from which
  the global scope is searched for those functions ([basic.lookup.general]/2, as `newE`'s): what the search finds are <new>'s
  declarations, or nothing, which stands for the implicit declarations of [basic.stc.dynamic.general]/2 (MODEL.md 3's S67
  [D]); no other scope can declare an allocation or deallocation function in the subset (/1, a program's declarations of
  operator functions stopping), so the unqualified lookup, argument-dependent lookup and `::`'s qualified one find the same
  set. Only the postfix-expression of a function call ([expr.call]/1); any other use stops. -/
  | allocFn : String → Nat → Expr

/-- initializer-clause: an expression or a braced-init-list ([dcl.init.general]/1), or a
designated-initializer-clause `.name brace-or-equal-initializer` inside a braced list. -/
inductive Init where
  | expr : Expr → Init
  | list : List Init → Init
  | desig : String → Init → Init
end

structure Param where
  name : String
  const : Bool
  ty : Ty
  /-- The event that declares it in its function parameter scope ([basic.scope.param]); `none`
  for an unnamed parameter. -/
  id : Option Nat := none
  /-- Its default argument, the initializer-clause after `=` ([dcl.fct.default]/1). -/
  dflt : Option Expr := none
  /-- S93: it was declared of an array type whose bound is zero, before [dcl.fct]/5 adjusted it to a pointer (`ty`):
  ill-formed by [dcl.array]/1 in the standard dialect, which semantic analysis checks (the dialects of Clang and GCC accept
  zero-length arrays, `Dialect.zeroLengthArray`). -/
  zeroBound : Bool := false

/-- S77: an alignment-specifier ([dcl.attr.grammar]/1, [dcl.align]) of a declaration, with its line: `alignas (
constant-expression )` holds the expression, `alignas ( nofun-type-id )` the expression `alignof ( nofun-type-id )`, whose
effect it has ([dcl.align]/3). The parser does not evaluate it; semantic analysis does, where the declaration is. -/
structure AlignSpec where
  line : Nat
  e : Expr

/-- A non-static data member declaration ([class.mem.general]), with its default member
initializer if it has one: `= clause`, or a braced list with `direct` ([class.mem.general]/12). -/
structure MemberDecl where
  name : String
  const : Bool
  ty : Ty
  access : Access
  line : Nat
  init : Option Init := none
  direct : Bool := false
  /-- A static data member ([class.static.data]), and declared `inline`. Its initializer is
  parsed where it appears: it is not a complete-class context ([class.mem.general]/10). -/
  static : Bool := false
  inline : Bool := false
  /-- Declared `constexpr` ([dcl.constexpr]/1): a static data member, implicitly inline, its declaration in
  the class its definition. -/
  constexpr : Bool := false
  /-- A bit-field ([class.bit]/1): the constant-expression of its width. An unnamed bit-field
  has the name "" and is not a member (/2). -/
  width : Option Expr := none
  /-- An anonymous union member ([class.union.anon]/1), named "": its type is the unnamed union,
  whose members are named as members of the class. -/
  anon : Bool := false
  /-- A base class subobject ([class.derived.general]/2), named "", which semantic analysis places
  among the first subobjects of the class, in the order of the base-specifiers; its access is that
  of its base-specifier. -/
  base : Bool := false
  /-- That of a virtual base class ([class.mi]/4). -/
  virt : Bool := false
  /-- The event that declares it as a member ([class.mem.general]/3); `none` if it has no name. For
  an anonymous union member, the events that declare its members' names as members of the class
  ([class.union.anon]/1). -/
  id : Option Nat := none
  anonIds : List Nat := []
  /-- The point at which its default member initializer was parsed, once the outermost class
  enclosing it was complete (the length of the log there, MODEL.md 2.4). -/
  initPoint : Nat := 0
  /-- S77: the alignment-specifiers appertaining to it ([dcl.align]/1): those at the start of its member-declaration
  ([class.mem.general]/23) and after its declarator-id ([dcl.meaning.general]/1), in order. -/
  aligns : List AlignSpec := []

/-- enum-specifier, [dcl.enum]. -/
structure EnumDef where
  id : Lookup.EnumId
  /-- Empty for an unnamed enumeration. -/
  name : String
  isScoped : Bool
  /-- enum-base: const-qualification is ignored, so only the type. -/
  base : Option Ty
  enumerators : List (String × Option Expr)
  line : Nat
  /-- The events that declare the enumeration's name ([basic.scope.pdecl]/3), its enumerators in
  its scope (/5), and an unscoped enumeration's enumerators in the scope that contains it, as
  members of a class there ([dcl.enum]/12); with what the innermost lookup there found of each
  before it ([basic.scope.scope]/4). The event of its completion ([dcl.enum]/6). -/
  nameId : Option Nat := none
  namePrior : Ref := {}
  ids : List Nat := []
  outerIds : List Nat := []
  outerPriors : List Ref := []
  done : Nat := 0
  /-- For an unnamed enumeration defined in a typedef declaration, its typedef name for linkage purposes
  ([dcl.typedef]/4): the first typedef-name the declaration declares to be of its type (`linkageName`). -/
  linkName : Option String := none

/-- mem-initializer, [class.base.init]/1: the mem-initializer-id, and its expression-list
(`paren`, as a list of initializer-clauses) or braced-init-list. -/
structure MemInit where
  name : String
  init : List Init
  paren : Bool
  line : Nat
  /-- The type the mem-initializer-id names, when lookup in the scope of the constructor's class,
  then in the enclosing scope, finds a type: a base class or the class itself (/2). -/
  ty : Option Ty := none
  /-- Otherwise the declarations that lookup found (/2, MODEL.md 14), which semantic analysis binds
  the mem-initializer-id to. -/
  ref : Ref := {}

structure VarDecl where
  name : String
  const : Bool
  ty : Ty
  init : Option Init
  /-- The outermost array bound is omitted (`T a[] = ...`), [dcl.array]. -/
  unknownBound : Bool := false
  /-- `T x{...}` without `=`: direct-list-initialization ([dcl.init.list]/1). -/
  direct : Bool := false
  /-- `T x(...)`: direct-initialization by an expression-list, held in `init` as a list
  ([dcl.init.general]/16). -/
  paren : Bool := false
  /-- The definition `T C::name ...` of a static data member of class `C` at namespace scope
  ([class.static.data]/3). -/
  member : Option Lookup.ClassId := none
  /-- An anonymous union variable ([class.union.anon]/1), named "": its members are named as
  variables. -/
  anon : Bool := false
  /-- The event that declares it ([basic.scope.pdecl]/1), and what the innermost lookup found of its
  name before it, which it must not conflict with ([basic.scope.scope]/4, [basic.scope.block]/2).
  For an anonymous union variable, the events that declare its members' names. -/
  id : Option Nat := none
  prior : Ref := {}
  anonIds : List Nat := []
  /-- Declared `static` ([dcl.stc]/4). A block variable so declared has static storage duration
  ([basic.stc.static]/1), and its dynamic initialization is performed the first time control passes
  through its declaration ([stmt.dcl]/3); so does an anonymous union variable of a block declared
  `static` ([class.union.anon]/2). One of namespace scope has internal linkage ([basic.link]/3), which
  nothing in the subset observes. -/
  static : Bool := false
  /-- Declared `constexpr` ([dcl.constexpr]/1, /6): the object is const, which `const` and `ty` already
  say (the parser makes a non-reference object const as if `const` were spelled, `constexprObj`), of literal
  type, initialized, constant-initializable and with constant destruction, as semantic analysis checks. -/
  constexpr : Bool := false
  /-- Declared `inline` ([dcl.inline]/2): an inline variable, at namespace scope. -/
  inline : Bool := false
  /-- S77: the alignment-specifiers appertaining to it ([dcl.align]/1): those at the start of its simple-declaration
  ([dcl.pre]/5) and after its declarator-id ([dcl.meaning.general]/1), in order. -/
  aligns : List AlignSpec := []

/-- A using-declarator at namespace or block scope ([namespace.udecl]): its terminal name, the events of
the declarations it names (/1), which the parser bound the name to at its locus ([basic.scope.pdecl]/4),
those the lookup for it found after discarding classes and enumerations ([basic.lookup.general]/4), whose
ambiguity semantic analysis judges ([basic.lookup.general]/1), the class its nested-name-specifier names,
if any (/7), and what the innermost lookup found of the name before it: the declarations of the scope and
those named by its using-declarators (`Ref.via`), which those it names must not potentially conflict with
(/10). -/
structure UsingDecl where
  name : String
  named : List Nat
  found : Ref := {}
  member : Option Lookup.ClassId := none
  prior : Ref := {}
  deriving Repr

/-- A using-declarator that is a member-declaration ([namespace.udecl]/3): its terminal name, the access
of its member-declaration (/16), the events of the declarations it names (/1), which the parser bound
the name to in the class scope at its locus ([basic.scope.pdecl]/4), what the lookup for it found
(`found`, whose ambiguity semantic analysis judges, [basic.lookup.general]/1), the class its
nested-name-specifier names if it names a class, and whether that is a base class of the class (/3:
otherwise it names only enumerators); its place in the member-specification (`MethodDef.place`); and the
declarations found that cannot be named at its point (`Lookup.State.inaccessible`), of which
[namespace.udecl]/14 forbids those it names: semantic analysis decides which, /11 leaving out base member
functions that correspond to one of the class. It declares no member ([class.mem.general]/4). -/
structure MemberUsing where
  name : String
  access : Access
  named : List Nat
  found : Ref := {}
  cls : Option Lookup.ClassId := none
  base : Bool := false
  line : Nat := 0
  place : Nat × Nat := (0, 0)
  inaccessible : List Nat := []
  deriving Repr

/-- A using-declarator that is a member-declaration and names a constructor ([namespace.udecl]/1,
[class.qual]/1: the search in the class `base` its nested-name-specifier names finds the
injected-class-name of `base`): the class inherits the constructors of its direct base class `base`
(/2, /3; [class.inhctor.init]). It binds no name (/2, note), so it is no event of the log, and its access
is ignored (/16); no access check is performed for it (/14). -/
structure InheritCtors where
  base : Lookup.ClassId
  line : Nat := 0
  deriving Repr

/-- A using-declarator that is a member-declaration and names `operator=` ([namespace.udecl]/1, an
operator-function-id): the assignment operators the search in the class `base` its nested-name-specifier
names finds ([class.member.lookup]), a base class of the current class (/3), with the access of its
member-declaration (/16). The search finds the implicitly declared ones too ([class.copy.assign]/2, /4),
which have no events, so it is no event of the log: semantic analysis takes the set from the complete class
`base` at the closing brace (`ClassInfo.assignSet`) and checks /8, /11 and /14 there (MODEL.md 2.1). -/
structure AssignUsing where
  base : Lookup.ClassId
  access : Access
  line : Nat := 0
  deriving Repr

/-- A static_assert-declaration ([dcl.pre]/1, /12, /13): its line, its constant-expression and the text of its
static_assert-message, an unevaluated-string ([lex.string.uneval]), if it has one. It declares nothing (no event,
MODEL.md 14): semantic analysis checks it at its place and it leaves nothing in the typed program. -/
structure StaticAssert where
  line : Nat
  cond : Expr
  msg : Option String := none

/-- A condition ([stmt.pre]/1): an expression, or (S79) a condition-declaration: the declaration of its decision variable
([stmt.pre]/5; one declarator with a brace-or-equal-initializer, declared as a block variable of the statement's block
scope at its locus, [basic.scope.pdecl]/1), and an id-expression naming it, whose value is the condition's ([stmt.pre]/6,
[stmt.switch]/2): its lookup set is the declaration's event ([D] MODEL.md 2.1: the parser builds it, no lookup). -/
inductive Cond where
  | expr : Expr → Cond
  | decl : VarDecl → Expr → Cond

mutual
/-- Statements, [stmt]. S79: `if` and `switch` with their init-statements ([stmt.pre]/1, [stmt.if]/3, [stmt.switch]/7), and a
`Cond` in `if`, `while`, `switch` and `for`. -/
inductive Stmt where
  | expr : Nat → Option Expr → Stmt
  | decl : Nat → List VarDecl → Stmt
  | block : List Stmt → Stmt
  | ifS : Nat → Option Stmt → Cond → Stmt → Option Stmt → Stmt
  | whileS : Nat → Cond → Stmt → Stmt
  | doS : Nat → Stmt → Expr → Stmt
  | forS : Nat → Option Stmt → Option Cond → Option Expr → Stmt → Stmt
  | ret : Nat → Option Expr → Stmt
  | brk : Nat → Stmt
  | cont : Nat → Stmt
  | switchS : Nat → Option Stmt → Cond → Stmt → Stmt
  /-- `case constant-expression : statement`, [stmt.label]. -/
  | caseS : Nat → Expr → Stmt → Stmt
  | defaultS : Nat → Stmt → Stmt
  | enumS : Nat → EnumDef → Stmt
  | classS : Nat → ClassDef → Stmt
  /-- `class-key identifier ;`, declaring the class with this id ([dcl.type.elab]/2), and the alignment-specifiers of its
  attribute-specifier-seq, which appertain to the class (/3; S77). -/
  | classFwd : Nat → String → Lookup.ClassId → List AlignSpec → Stmt
  /-- Several statements in the enclosing scope: a declaration that defines an
  enumeration and declares variables of it. -/
  | seq : List Stmt → Stmt
  /-- A type alias declaration ([dcl.typedef]): it declares names and does nothing else. -/
  | alias : Nat → Stmt
  /-- try-block ([except.pre]/1, /2): its compound-statement, a block of its own, and its handler-seq. -/
  | tryS : Nat → List Stmt → List Handler → Stmt
  /-- A function declaration at block scope ([dcl.meaning.general]/3): its line, return type, name and
  parameters, the event that binds its name in the block scope and what the innermost lookup found
  before it, and the innermost enclosing namespace, to which the function belongs (`none` for the
  global namespace). The return type is const-qualified (`FunDef.retConst`) and the type. Last, whether it is
  declared `constexpr` ([dcl.constexpr]/1, /2; S51). -/
  | funDecl : Nat → Bool → Ty → String → List Param → Nat → Ref → Option Lookup.NsId → Bool → Stmt
  /-- A using-declaration at block scope, one using-declarator ([namespace.udecl]/1, footnote: one with
  several is a sequence of using-declarations): it declares a name and does nothing at run time. -/
  | usingD : Nat → UsingDecl → Stmt
  /-- A static_assert-declaration at block scope, a block-declaration ([dcl.pre]/1). -/
  | staticAssert : StaticAssert → Stmt

/-- handler ([except.pre]/1): `catch ( exception-declaration ) compound-statement`. The handler
introduces one block scope, which its compound-statement does not repeat ([basic.scope.block]/1). -/
structure Handler where
  line : Nat
  /-- The exception-declaration: a type-specifier-seq with a declarator or an abstract-declarator,
  declared as a parameter is (its name, if any, in the handler's scope, by the event `id`); `none` for
  `...` ([except.handle]/5). -/
  decl : Option Param
  /-- The event that opened the handler's block scope, by which a variable without a name is keyed
  (MODEL.md 3). -/
  scope : Nat
  body : List Stmt

/-- class-specifier, [class.pre]. -/
structure ClassDef where
  id : Lookup.ClassId
  /-- Empty for an unnamed class. -/
  name : String
  /-- Defined with the class-key `class`, so members are private by default ([class.access.general]/3). -/
  isClass : Bool
  members : List MemberDecl
  methods : List MethodDef
  line : Nat
  /-- The nested classes and member enumerations it defines ([class.nest], [dcl.enum]), in
  order, each with the number of data members declared before it. -/
  nested : List (Nat × NestedDef) := []
  /-- The class it is a member of ([class.nest]), for a nested class. -/
  outer : Option Lookup.ClassId := none
  /-- Defined with the class-key `union` ([class.union.general]/1). -/
  isUnion : Bool := false
  /-- Its base-clause ([class.derived.general]/1): the direct base classes in the order of their
  base-specifiers, each with the access of its base-specifier ([class.access.base]/2). -/
  bases : List (Lookup.ClassId × Access) := []
  /-- The indices of its base-specifiers that contain `virtual`, which specify virtual base classes
  ([class.mi]/4). -/
  virtualBases : List Nat := []
  /-- Marked `final` ([class.pre]/1). -/
  final : Bool := false
  /-- The event of its completion, at its closing brace ([class.mem.general]/8). -/
  done : Nat := 0
  /-- Its member using-declarators ([namespace.udecl]/3), in order. -/
  usings : List MemberUsing := []
  /-- Its using-declarators that name constructors of its direct base classes ([namespace.udecl]/2,
  /3), in order. -/
  inherits : List InheritCtors := []
  /-- Its using-declarators naming `operator=`, in order (`AssignUsing`). -/
  assignUsings : List AssignUsing := []
  /-- Defined in a header of the implementation (`PP.Origin.impl`, component 12): its member functions,
the implicitly declared ones included, are the library's (`Env.implFun`). -/
  impl : Bool := false
  /-- The names of the type aliases its member-specification declares ([class.mem.general]/5: nested
  types, members other than member classes and enumerations, which [dcl.typedef]/5 restricts), in order. -/
  typeAliases : List String := []
  /-- For an unnamed class defined in a typedef declaration, its typedef name for linkage purposes
  ([dcl.typedef]/4): the first typedef-name the declaration declares to be of its type, with the line of
  that declarator (`linkageName`). -/
  linkName : Option (String × Nat) := none
  /-- Its static_assert-declarations ([class.mem.general]/1), in order, each with its place in the
  member-specification (as `MethodDef.place`): it is checked there, the class incomplete and only the members
  declared before it found (it is not a complete-class context, [class.mem.general]/8). -/
  asserts : List ((Nat × Nat) × StaticAssert) := []
  /-- S77: the alignment-specifiers of its class-head, after the class-key, which appertain to the class ([class.pre]/2,
  [dcl.align]/1). -/
  aligns : List AlignSpec := []
  /-- S79: its member-declarations `class-key attribute-specifier-seq identifier ;` with alignment-specifiers ([dcl.type.elab]/2,
  /3), each with its place (as `asserts`), the member class it declares, its line and the specifiers, which appertain to the member
  class ([dcl.align]/1) and which [dcl.align]/6 compares with its definition's. -/
  fwds : List ((Nat × Nat) × Lookup.ClassId × Nat × List AlignSpec) := []

/-- A nested type defined in a member-specification ([class.mem.general]/4): a class, or an
enumeration with the access of its member-declaration. -/
inductive NestedDef where
  | cls : ClassDef → NestedDef
  | enm : EnumDef → Access → NestedDef

/-- A non-static member function declared in its class ([class.mfct]): its declarator, the
cv-qualifier-seq (`const` or none, [class.mfct.non.static]/2), and the body when the
declaration is a definition. The body is parsed at the end of the class, a complete-class
context ([class.mem.general]/11). -/
structure MethodDef where
  name : String
  ret : Ty
  params : List Param
  const : Bool
  access : Access
  body : Option (List Stmt)
  line : Nat
  /-- A constructor ([class.ctor.general]/1), named here by its class. -/
  ctor : Bool := false
  /-- `explicit`, [class.conv.ctor]/2. -/
  explicit : Bool := false
  /-- `= delete` and `= default` on this, the first declaration ([dcl.fct.def.delete],
  [dcl.fct.def.default]). -/
  deleted : Bool := false
  defaulted : Bool := false
  /-- S89: the text of the unevaluated-string of its deleted-function-body, if it has one, for the diagnostics of
  [dcl.fct.def.delete]/2's recommended practice (`Parse.deleteText`). -/
  deleteText : Option String := none
  /-- The ctor-initializer of a constructor definition ([class.base.init]/1). -/
  memInits : List MemInit := []
  /-- A destructor ([class.dtor]/1), named `~C`. -/
  dtor : Bool := false
  /-- A static member function ([class.static.mfct]). -/
  static : Bool := false
  /-- The ref-qualifier ([dcl.fct]/1): `some false` for `&`, `some true` for `&&`. -/
  refQual : Option Bool := none
  /-- The event that declares it as a member ([class.mem.general]/3); `none` for a constructor or
  destructor, which lookup does not find by name. -/
  id : Option Nat := none
  /-- The point at which its body was parsed, once the outermost class enclosing it was complete
  (MODEL.md 2.4). -/
  bodyPoint : Nat := 0
  /-- Declared with the function-specifier `virtual` ([dcl.fct.spec]/2), with a pure-specifier
  ([class.mem.general]/1, [class.abstract]/2), and with the virt-specifiers `override` and `final`
  ([class.mem.general]/19, [class.virtual]/4, /5). Whether it is virtual, which it also is when it
  overrides a virtual function ([class.virtual]/1), semantic analysis decides at the class's closing
  brace. -/
  virt : Bool := false
  pure : Bool := false
  override : Bool := false
  final : Bool := false
  /-- Declared with the noexcept-specifier `noexcept` ([except.spec]/1, /2): only in a header of the
  implementation (`Parse.implNoexcept`). -/
  noexcept : Bool := false
  /-- Its return type is const-qualified (`FunDef.retConst`). -/
  retConst : Bool := false
  /-- Its place in the member-specification: the numbers of data members (static ones and unnamed
  bit-fields included) and of nested classes and enumerations declared before it, by which semantic
  analysis reaches its point of declaration among them ([basic.scope.pdecl]/1). -/
  place : Nat × Nat := (0, 0)
  /-- Declared `constexpr` ([dcl.constexpr]/1, /2): a constexpr function, constructor or destructor (S51). -/
  constexpr : Bool := false

end

structure FunDef where
  line : Nat
  ret : Ty
  name : String
  params : List Param
  /-- `none` for a declaration that is not a definition. -/
  body : Option (List Stmt)
  /-- Its return type is const-qualified at the top level: `const T` with `T` neither an array nor a
  reference type ([dcl.fct]/1: the return type is part of the function type; [dcl.ref]/1 ignores a const
  a typedef-name introduces on a reference type). A prvalue of class type keeps it ([expr.type]/2). -/
  retConst : Bool := false
  /-- Declared with C language linkage, [dcl.link]. -/
  cLinkage : Bool := false
  /-- An out-of-class definition `C::name` of a member function of class `C`
  ([class.mfct]/2), with its cv-qualifier-seq. -/
  member : Option Lookup.ClassId := none
  const : Bool := false
  /-- Its ref-qualifier, as `MethodDef.refQual`. -/
  refQual : Option Bool := none
  /-- An out-of-class constructor definition `C::C(...)`, with its ctor-initializer. -/
  ctor : Bool := false
  memInits : List MemInit := []
  /-- An out-of-class destructor definition `C::~C()`. -/
  dtor : Bool := false
  /-- For a function that is not a member, its target scope: the namespace it belongs to, `none` for
  the global namespace, and that namespace's scope ([basic.scope.scope]/2, [dcl.meaning.general]/3). -/
  ns : Option Lookup.NsId := none
  nsScope : Lookup.ScopeId := ⟨0⟩
  /-- Its declarator-id is a qualified-id that nominates that namespace ([dcl.meaning.general]/3): it
  redeclares a function declared there, and binds no name. -/
  qualified : Bool := false
  /-- For a function that is not a member, the event that declares it ([basic.scope.pdecl]/1), and
  what the innermost lookup found of its name before it ([basic.scope.scope]/4). -/
  id : Option Nat := none
  prior : Ref := {}
  /-- Declared `static` at namespace scope ([dcl.stc]/4): its name has internal linkage
  ([basic.link]/3), as every declaration of the function gives it ([dcl.stc]/6). -/
  static : Bool := false
  /-- Declared `inline` ([dcl.inline]/2): an inline function, which a definition before its first inline
  declaration makes ill-formed (/4). -/
  inline : Bool := false
  /-- Declared `constexpr` ([dcl.constexpr]/1, /2): a constexpr function, constructor or destructor (S51). -/
  constexpr : Bool := false
  /-- S62: declared with `noexcept` ([except.spec]/2), which only the implementation's headers have (`Parse.implNoexcept`):
  the global allocation and deallocation functions of <new>. -/
  noexcept : Bool := false
  /-- S86: its function-body is `= default ;` (an explicitly-defaulted definition, [dcl.fct.def.default]/1) or a
  deleted-function-body (`= delete ;`, `= delete ( unevaluated-string ) ;`, [dcl.fct.def.delete]/1): a definition, with the body
  `some []` and no block scope. -/
  defaulted : Bool := false
  deleted : Bool := false
  /-- S89: the text of the unevaluated-string of its deleted-function-body, if it has one (`Parse.deleteText`). -/
  deleteText : Option String := none

inductive TopDecl where
  | func : FunDef → TopDecl
  | vars : Nat → List VarDecl → TopDecl
  | enumD : Nat → EnumDef → TopDecl
  | classD : Nat → ClassDef → TopDecl
  /-- A using-declarator at namespace scope ([namespace.udecl]). -/
  | usingD : Nat → UsingDecl → TopDecl
  /-- A static_assert-declaration at namespace scope ([dcl.pre]/1). -/
  | staticAssert : StaticAssert → TopDecl
  /-- S77: `class-key attribute-specifier-seq identifier ;` at namespace scope with alignment-specifiers ([dcl.type.elab]/3:
  they appertain to the class, `ClassId`), for [dcl.align]/6; without any, the declaration is in the log only. -/
  | classFwd : Nat → Lookup.ClassId → List AlignSpec → TopDecl

end Cxx
