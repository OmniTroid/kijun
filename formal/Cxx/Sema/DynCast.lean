import Cxx.Sema.Access
/-! The run-time check of `dynamic_cast` ([expr.dynamic.cast]/8, /9), a pure function of the data
semantic analysis writes into the program for each polymorphic class (`Program.dynClasses`) and of
what the record of the dynamic type gives the machine: the class of the most derived object and the
canonical path of the subobject the operand points to in it. Mirrored by `src/lang/dyncast.h`; the
machine applies it (MODEL.md 14). -/
namespace Cxx.DynCast
open Cxx.Lookup (ClassId)

/-- A base class subobject of an object of a class, as semantic analysis knows it: its identity
(`Access.Sub`: the virtual base class it is or is in, if any, and the path of non-virtual
base-specifiers from there or from the object), its canonical path in a most derived object of the
class (`Layouts.canon`: through the index of a virtual base class after the members), its class, and
whether it is a public base class subobject of the object (`View.subAccess`: the most accessible path,
[class.paths]/1, [class.access.base]/1). -/
structure DynSub where
  sub : Access.Sub
  path : List Nat
  cls : ClassId
  pub : Bool
  deriving DecidableEq, Repr

/-- A polymorphic class and its base class subobjects, each once ([class.mi]/6: one for each virtual
base class however many paths reach it). -/
structure DynClass where
  cls : ClassId
  subs : List DynSub
  deriving Repr

/-- The subobject `s` of an object of the class of the subobject `x` of an object, as a subobject of
that object: one in a virtual base class subobject is the one the object has ([class.mi]/6); one in
the non-virtual part of `x`'s class is at the path from `x`. -/
def within (x s : Access.Sub) : Access.Sub :=
  match s.virt with
  | some _ => s
  | none => { virt := x.virt, path := x.path ++ s.path }

/-- The object itself, of class `m.cls`, as a candidate result of the first step: the empty path. -/
def self (m : DynClass) : DynSub := { sub := {}, path := [], cls := m.cls, pub := true }

/-- Whether the subobject `x` (of the most derived object of class `m.cls`, or that object) is derived
from the subobject at the canonical path `sp`: the latter is one of `x`'s base class subobjects, by
the table of `x`'s class (`tables`); with `pub`, also a public one of `x` ([expr.dynamic.cast]/9). -/
def derives (tables : ClassId → Option DynClass) (m : DynClass) (x : DynSub) (sp : List Nat) (pub : Bool) : Bool :=
  match tables x.cls with
  | some c => m.subs.any fun g => g.path == sp &&
      c.subs.any fun e => within x.sub e.sub == g.sub && (!pub || e.pub)
  | none => false

/-- The element of a list of one element. -/
def one {α : Type} : List α → Option α
  | [x] => some x
  | _ => none

/-- The second step of [expr.dynamic.cast]/9: the subobject at `sp` is a public base class subobject
of the most derived object, and its class has a base class of class `c` that is unambiguous (one
subobject, [class.member.lookup]/10) and public: the path of that subobject. -/
def cross (m : DynClass) (sp : List Nat) (c : ClassId) : Option (List Nat) :=
  if m.subs.any (fun g => g.path == sp && g.pub) then
    match one (m.subs.filter (·.cls == c)) with
    | some f => if f.pub then some f.path else none
    | none => none
  else none

/-- [expr.dynamic.cast]/9: the run-time check of a cast of a pointer to the subobject at the canonical
path `sp` of the most derived object, of class `m.cls`, to a pointer to class `c`: the canonical path of
the result in that object, or `none` when it fails (/10: the null pointer value). First, if the
subobject is a public base class subobject of a `c` object (`m`'s own object among them) and only one
`c` object is derived from it, that object; otherwise the second step (`cross`). -/
def cast (tables : ClassId → Option DynClass) (m : DynClass) (sp : List Nat) (c : ClassId) : Option (List Nat) :=
  match one (((self m :: m.subs).filter (·.cls == c)).filter (derives tables m · sp false)) with
  | some x => if derives tables m x sp true then some x.path else cross m sp c
  | none => cross m sp c

end Cxx.DynCast
