import Cxx.Sema.Types
/-! Pointers to data members (MODEL.md 9.1, 14): their values, the conversions between a base and a
derived class ([conv.mem]/2, [expr.static.cast]/11), indirection ([expr.mptr.oper]/4) and equality
([expr.eq]/5). Semantic analysis forms the values of `&C::m` and decides the path of each conversion;
the machine and constant evaluation apply these functions, so both have one meaning of a value. -/
namespace Cxx
open Lookup (ClassId)

/-- A pointer to data member value that is not the null member pointer value, of a type `T X::*`
(MODEL.md 9.1, 14 [I]): the class `cls` of which the original member is a direct member, its path
there (`member`: `[k]` for the member `k` among the subobjects of `cls`, `[k, j]` for the member `j`
of the anonymous union member `k`, [class.mem.general]/3), and how `X` and `cls` are related, at most
one of the two parts not empty:
- `down`, the path of base-specifiers from `X` to its base class subobject of class `cls`, after
  implicit conversions to derived classes ([conv.mem]/2: the member "as if it were a member of the
  derived class", in `X`'s instance of `cls`);
- `up`, the path of base-specifiers from `cls` to its base class subobject of class `X`, after
  `static_cast` to base classes ([expr.static.cast]/11): the value applies to an object of class `X`
  that is that subobject of an object of class `cls`.
The steps are never virtual: [conv.mem]/2 and [expr.static.cast]/11 exclude transitively virtual base
classes ([class.mi]/4). `&C::m` is `{ cls := C, member := path }`, the value S13 gave it. -/
structure MemPtrV where
  cls : ClassId
  up : List Nat := []
  down : List Nat := []
  member : List Nat
  deriving DecidableEq, Repr

namespace MemPtr

/-- `xs` without its suffix `s`, if it ends with `s`. -/
def cutSuffix (xs s : List Nat) : Option (List Nat) :=
  if s.length ≤ xs.length && xs.drop (xs.length - s.length) == s then some (xs.take (xs.length - s.length))
  else none

/-- [conv.mem]/2: the value converted from a pointer to member of class `X` to one of the complete
class `d` derived from it, `p` being the path of base-specifiers from `d` to its base class subobject
of class `X` (the unique one, not through a virtual base class): it refers to the member in `d`'s
instance of `X`. Without `up` that is `p` before `down`. With `up`, the value applies to the `X`
subobject at `up` of an object of class `cls`; the result is defined if that subobject is `d`'s at `p`,
either `d` being the base class subobject of `cls` at the rest of `up` (`up` ends with `p`), or `cls`
the base class subobject of `d` at the rest of `p` (`p` ends with `up`), the classes checked by the
layouts; otherwise it is undefined (`none`; "`D` does not contain the original member and is not a
base class of the class containing the original member", read per subobject, MODEL.md 14 [I]). -/
def toDerived (L : Layouts) (d : ClassId) (p : List Nat) (v : MemPtrV) : Option MemPtrV :=
  if v.up.isEmpty then some { v with down := p ++ v.down }
  else match cutSuffix v.up p with
    | some q => if L.typeAt (.classT v.cls) q == .classT d then some { v with up := q } else none
    | none => match cutSuffix p v.up with
      | some q => if L.typeAt (.classT d) q == .classT v.cls then some { v with up := [], down := q } else none
      | none => none

/-- [expr.static.cast]/11: the value converted from a pointer to member of class `X` to one of its
base class `b` at the path of base-specifiers `p` from `X` (unambiguous, not through a virtual base
class). The result points to the original member if `b` contains it (`down` starts with `p`: what is
left of `down` leads from `b` to `cls`) or is a base class of the class containing it (`p` starts with
`down`, or the value has `up`: `b` is the base class subobject of `cls` at `up` and the rest of `p`);
otherwise it is undefined (`none`; per subobject, MODEL.md 14 [I]). -/
def toBase (p : List Nat) (v : MemPtrV) : Option MemPtrV :=
  if !v.up.isEmpty || v.down.isEmpty then some { v with up := v.up ++ p }
  else if p.isPrefixOf v.down then some { v with down := v.down.drop p.length }
  else if v.down.isPrefixOf p then some { v with up := p.drop v.down.length, down := [] }
  else none

/-- [expr.mptr.oper]/2, /4: the path of the subobject that `E1.*E2` designates, for `E1` the object at
`obj` in an allocation of type `root` and `E2` the value: the value's `down` and `member` after the
object's path; with `up`, after the path of the object of class `cls` of which the object is the base
class subobject at `up`. Otherwise its most derived object does not contain the member (`none`). -/
def apply (L : Layouts) (root : Ty) (obj : List Nat) (v : MemPtrV) : Option (List Nat) :=
  if v.up.isEmpty then some (obj ++ v.down ++ v.member)
  else match cutSuffix obj v.up with
    | some o => if L.typeAt root o == .classT v.cls then some (o ++ v.down ++ v.member) else none
    | none => none

/-- The object `apply` starts from: the object `E1` designates, or with `up` the object of class `cls` of
which it is the base class subobject at `up`; `apply`'s subobject is reached from it by `down` and
`member` (`apply_origin` in `Formal/MemPtr.lean`), the steps the machine checks ([class.cdtor]/1, /3). -/
def origin (L : Layouts) (root : Ty) (obj : List Nat) (v : MemPtrV) : Option (List Nat) :=
  if v.up.isEmpty then some obj
  else match cutSuffix obj v.up with
    | some o => if L.typeAt root o == .classT v.cls then some o else none
    | none => none

/-- Whether two classes are one class or one a base class of the other ([class.derived.general]/2). -/
def related (L : Layouts) (a b : ClassId) : Bool :=
  a == b || (L.baseClasses 1000 a).contains b || (L.baseClasses 1000 b).contains a

/-- [expr.eq]/5: whether two values of a pointer to data member type `T X::*` compare equal, `none`
where the result is unspecified. Two null member pointer values are equal, a null one and another
unequal. A value refers to a member of `cls` if it has `up`, and otherwise to a member of `X` ([conv.mem]/2:
"as if it were a member of the derived class"; MODEL.md 14 [I]): two of different classes neither a
base class of the other give an unspecified result. Otherwise they are equal if they select the same
subobject of a hypothetical object of class `X`: the same `up` and `down`, and the same first `n` steps
of `member`, which semantic analysis chose from `X`: 0 for a union, all of whose members compare equal
(it has no base class, so no part either), 1 for another class, whose members of one anonymous union
member do (`TExpr.memPtrCmp`, `Env.memPtrDepth`). -/
def _root_.Cxx.memPtrEq (L : Layouts) (n : Nat) : Option MemPtrV → Option MemPtrV → Option Bool
  | none, none => some true
  | some a, some b =>
    if !a.up.isEmpty && !b.up.isEmpty && a.cls != b.cls then
      if related L a.cls b.cls then some false else none
    else some (a.up == b.up && a.down == b.down && a.member.take n == b.member.take n)
  | _, _ => some false

end MemPtr
end Cxx
