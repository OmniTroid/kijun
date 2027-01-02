import Cxx.Sema.Overload
/-! Whether a handler matches an exception object ([except.handle]/3), a pure function of the type of
the exception object, the type of the handler and a table semantic analysis writes into the program
for each class thrown, as an object or through a pointer (`Program.excClasses`): its unambiguous public
base classes, each with a path of base-specifiers to its subobject. The machine applies it to the
handlers of each try block, in order ([except.handle]/4), and the conversion it gives initializes the
handler's variable ([except.handle]/15). Mirrored by `src/lang/except.h` (MODEL.md 14). -/
namespace Cxx.Catch
open Cxx.Lookup (ClassId)

/-- A class that is thrown and its unambiguous public base classes ([except.handle]/3): each class `b`
of which the class has exactly one base class subobject ([class.member.lookup]/10) that is a public
base class subobject (the most accessible path, [class.paths]/1, `View.subAccess`), with a path of
base-specifiers from the class to it, the first one (`View.path?`). -/
structure ExcClass where
  cls : ClassId
  bases : List (ClassId × List Nat)
  deriving Repr

/-- How the handler's variable is initialized from an exception object it matches ([except.handle]/15):
from the exception object itself, which is of the handler's type ignoring the top-level
cv-qualifiers or converts to it by a qualification conversion ([conv.qual]); from its base class
subobject at the path of base-specifiers; from its value, a pointer to an object of class `d`
converted to a pointer to its base class subobject at the path ([conv.ptr]/3), or a pointer converted
to a pointer to void ([conv.ptr]/2), or the null pointer value of `std::nullptr_t` converted to the
null pointer or null member pointer value ([conv.ptr]/1, [conv.mem]/1); or, for `...`, nothing. -/
inductive Conv where
  | same
  | qual
  | base : List Nat → Conv
  | ptrBase : ClassId → List Nat → Conv
  | toVoid
  | null
  | any
  deriving DecidableEq, Repr

/-- The path to the unambiguous public base class `b` of the class `d`, by `d`'s table. -/
def baseOf (tables : ClassId → Option ExcClass) (d b : ClassId) : Option (List Nat) :=
  (tables d).bind fun c => (c.bases.find? (·.1 == b)).map (·.2)

/-- [except.handle]/3: whether a handler of type `h` (after the adjustment of /2; a reference type
`.ref c t` for a reference) matches an exception object of type `e` (whose top-level cv-qualifiers
[expr.throw]/2 removed), and how its variable is then initialized. The handler is of type `cv T` or
`cv T&` and `E` is `T` (ignoring the top-level cv-qualifiers, which `Ty` does not carry at the top) or
`T` is an unambiguous public base class of `E`; or it is of type `cv T` or `const T&` with `T` a pointer
or pointer-to-member type, and `E` converts to `T` by a standard pointer conversion not to a pointer to
a private, protected or ambiguous base class, by a qualification conversion, or both, or `E` is
`std::nullptr_t`. A pointer-to-member conversion ([conv.mem]) is not among them, so `int B::*` does not
match a handler of type `int D::*`. -/
def matchConv (tables : ClassId → Option ExcClass) (h e : Ty) : Option Conv :=
  let (t, isRef, toConst) := match h with
    | .ref c t _ => (t, true, c)
    | t => (t, false, false)
  if t == e then some .same
  else match t, e with
  | .classT b, .classT d => (baseOf tables d b).map .base
  | _, _ =>
    -- the third and fourth bullets: `cv T` or `const T&`
    if isRef && !toConst then none
    else match t, e with
    | .ptr .., .basic .nullptrT | .memPtr .., .basic .nullptrT => some .null
    | .ptr tc tt, .ptr ec et =>
      if Overload.qualConv e t then some .qual
      -- [conv.ptr]/2: to a pointer to void, keeping the qualification ([conv.qual]); from an object pointer type only (S92: a
      -- pointer to function converts to none)
      else if tt == .basic .void then (if (tc || !ec) && !(match et with | .func .. => true | _ => false) then some .toVoid else none)
      -- [conv.ptr]/3: to a pointer to an unambiguous public base class, then [conv.qual]
      else match tt, et with
        | .classT b, .classT d => if tc || !ec then (baseOf tables d b).map (.ptrBase d) else none
        | _, _ => none
    | .memPtr .., .memPtr .. => if Overload.qualConv e t then some .qual else none
    | _, _ => none

/-- A handler, `none` for `...`, which matches any exception ([except.handle]/5). -/
def handles (tables : ClassId → Option ExcClass) (h : Option Ty) (e : Ty) : Option Conv :=
  match h with
  | none => some .any
  | some h => matchConv tables h e

/-- [except.handle]/4: the first of a try block's handlers that matches, with its position. -/
def select (tables : ClassId → Option ExcClass) (hs : List (Option Ty)) (e : Ty) : Option (Nat × Conv) :=
  (hs.zipIdx.findSome? fun (h, k) => (handles tables h e).map (k, ·))

/-- Whether a reference handler binds its reference to the exception object, or to its base class
subobject, rather than to a temporary holding the converted value ([dcl.init.ref]/5: the exception
object is reference-compatible with the referenced type, [except.handle]/15). -/
def Conv.direct : Conv → Bool
  | .same | .qual | .base _ | .any => true
  | .ptrBase .. | .toVoid | .null => false

end Cxx.Catch
