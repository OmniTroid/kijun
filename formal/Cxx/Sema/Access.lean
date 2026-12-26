import Cxx.Syntax.Ast
/-! Accessibility of base classes and of their members ([class.access.base], [class.paths],
[class.protected]), and the base class subobjects of a class ([class.mi]/4): each class has a list
of direct base classes, some of them virtual; each occurrence of a non-virtual base class in the
lattice of bases is a distinct base class subobject, and each virtual base class one subobject
shared by all the subobjects that have it as a virtual base class (/6). The access rules follow the
paths of base-specifiers ([class.paths]/1); a subobject is identified by `Sub`. The parser uses
these rules for member types and semantic analysis for every other member, each with its own view
of the classes and of the point `R` where a name is used. -/
namespace Cxx.Access
open Cxx.Lookup (ClassId)

/-- What the rules need to know: the direct base classes of each class, in the order of their
base-specifiers, with the access of each ([class.derived.general]/1, [class.access.base]/1, /2);
the declared access of a member in the class that declares it; and the classes of which `R` occurs
in a direct member ([class.access.base]/4, /5; the subset has no friends). -/
structure View where
  bases : ClassId → List (ClassId × Access)
  /-- The indices of the base-specifiers of each class that contain `virtual` ([class.mi]/4). -/
  virtualBases : ClassId → List Nat := fun _ => []
  inMember : List ClassId
  /-- Any member can be named at `R` (a declaration whose access is checked again later). -/
  any : Bool := false

def View.isIn (v : View) (c : ClassId) : Bool := v.any || v.inMember.contains c

/-- The paths from class `d` to its base class subobjects of class `b` ([class.mi]/4, /5): each
the list of the indices of the base-specifiers followed from `d`, which are also the indices of the
base class subobjects among the subobjects of each class on the way ([class.derived.general]/2);
`[]` for `d` itself. In declaration order of the base-specifiers, depth first. -/
def View.paths (v : View) : Nat → ClassId → ClassId → List (List Nat)
  | 0, _, _ => []
  | fuel + 1, d, b =>
    (if d == b then [[]] else []) ++
    ((v.bases d).zipIdx.flatMap fun ((x, _), k) => (v.paths fuel x b).map (k :: ·))

/-- The classes `c` and its base classes, each once, `c` first, then depth first in the order of
the base-specifiers. -/
def View.closure (v : View) (c : ClassId) : List ClassId :=
  go 1000 [c] []
where
  go : Nat → List ClassId → List ClassId → List ClassId
    | 0, _, acc => acc
    | _ + 1, [], acc => acc
    | fuel + 1, x :: xs, acc =>
      if acc.contains x then go fuel xs acc
      else go fuel ((v.bases x).map (·.1) ++ xs) (acc ++ [x])

/-- The classes of the base class subobjects of an object of class `c` and of `c` itself, one for
each occurrence of a class in the lattice of its bases ([class.mi]/4): `c`, then those of each
direct base class in turn. -/
def View.lattice (v : View) : Nat → ClassId → List ClassId
  | 0, _ => []
  | fuel + 1, c => c :: (v.bases c).flatMap fun (b, _) => v.lattice fuel b

/-- `d` is derived, directly or indirectly, from `b` ([class.derived.general]/2). -/
def View.derived (v : View) (d b : ClassId) : Bool := d != b && !(v.paths 1000 d b).isEmpty


/-- The class reached from `d` by following the path of base-specifiers `p`. -/
def View.follow (v : View) : ClassId → List Nat → ClassId
  | d, [] => d
  | d, k :: p => match (v.bases d)[k]? with
    | some (x, _) => v.follow x p
    | none => d

/-- [class.access.base]/1: a member accessible as `inner` in a base class is accessible as this in
a class derived through a base-specifier with access `spec`; a private member of the base is not
accessible as a member of the derived class at all (`none`, the footnote). -/
def inherit (inner : Option Access) (spec : Access) : Option Access :=
  match inner, spec with
  | some .pub, s => some s
  | some .prot, .pub => some .prot
  | some .prot, s => some s
  | _, _ => none

/-- Whether the base-specifier `k` of class `d` specifies a virtual base class ([class.mi]/4). -/
def View.isVirtual (v : View) (d : ClassId) (k : Nat) : Bool := (v.virtualBases d).contains k

/-- A subobject of an object of a class `d` that is `d`'s object or one of its base class subobjects
([class.mi]/4, /6, /7): for each distinct occurrence of a non-virtual base class in the lattice of
`d` a distinct subobject, and for each distinct virtual base class one, shared by every subobject
that has it as a virtual base class. Identified by the virtual base class whose subobject it is or
is in, if it is in one (`virt`, the class reached by the last virtual base-specifier of any path of
base-specifiers to it), and the path of non-virtual base-specifiers from there, or from `d`'s object
if it is in none. Without virtual base classes `virt` is `none` and `path` is the path of
base-specifiers (`View.paths`). -/
structure Sub where
  virt : Option ClassId := none
  path : List Nat := []
  deriving DecidableEq, Repr

/-- A subobject of an object of a direct base class `b` of `d`, the base-specifier `k`, as a
subobject of `d`'s object: one in a virtual base class of `b` is the one in `d`'s (/6); else, through
a virtual base-specifier, it is in `d`'s virtual base class `b`, at the same path; else at the path
through `k`. -/
def Sub.under (virt : Bool) (b : ClassId) (k : Nat) (s : Sub) : Sub :=
  match s.virt with
  | some _ => s
  | none => if virt then { virt := some b, path := s.path } else { s with path := k :: s.path }

/-- The subobject of an object of class `d` reached by the path of base-specifiers `p`. -/
def View.subOf (v : View) (d : ClassId) (p : List Nat) : Sub := go d p {}
where
  go : ClassId → List Nat → Sub → Sub
    | _, [], s => s
    | x, k :: p, s => match (v.bases x)[k]? with
      | some (b, _) => if v.isVirtual x k then go b p { virt := some b } else go b p { s with path := s.path ++ [k] }
      | none => s

/-- The class of the subobject `s` of an object of class `d`. -/
def View.classOf (v : View) (d : ClassId) (s : Sub) : ClassId := v.follow (s.virt.getD d) s.path

/-- The virtual base classes of class `d` ([class.mi]/4), direct or indirect: those of the virtual
base-specifiers of `d` and of its base classes. -/
def View.virtualClasses (v : View) (d : ClassId) : List ClassId :=
  ((v.closure d).flatMap fun x => (v.bases x).zipIdx.filterMap fun ((b, _), k) =>
    if v.isVirtual x k then some b else none).eraseDups

/-- The subobject `x` of an object of class `d` is a base class subobject of its subobject `y`: in
the same virtual base class or in none, below it on the path; or in a virtual base class of `y`'s
class, which `y` shares ([class.mi]/6). -/
def View.isBaseSub (v : View) (d : ClassId) (x y : Sub) : Bool :=
  x != y && match x.virt with
    | some w => (y.virt == some w && y.path.isPrefixOf x.path) || (v.virtualClasses (v.classOf d y)).contains w
    | none => y.virt.isNone && y.path.isPrefixOf x.path

/-- The base class subobjects of class `b` of an object of class `d` (`d`'s object itself if `b` is
`d`), each once however many paths of base-specifiers reach it. -/
def View.subs (v : View) (d b : ClassId) : List Sub := ((v.paths 1000 d b).map (v.subOf d)).eraseDups

/-- A path from `d` to its base class subobject of class `b`, if there is exactly one such subobject:
`b` is `d` or an unambiguous base class of `d` ([class.member.lookup]/10); a virtual base class
reached by several paths is one subobject ([class.mi]/6), and the first path reaches it. -/
def View.path? (v : View) (d b : ClassId) : Option (List Nat) :=
  match v.subs d b with
  | [_] => (v.paths 1000 d b).head?
  | _ => none

/-- A path from `d` to its virtual base class subobject of class `v` ([class.mi]/6), whatever other
subobjects of class `v` it has. -/
def View.virtualPath? (v : View) (d w : ClassId) : Option (List Nat) :=
  (v.paths 1000 d w).find? fun p => v.subOf d p == { virt := some w }

/-- `b` is a base class of `d` of which `d` has more than one base class subobject: an ambiguous
base class ([class.member.lookup]/10, [conv.ptr]/3). -/
def View.ambiguous (v : View) (d b : ClassId) : Bool := (v.subs d b).length > 1

/-- Some path from `d` to a base class subobject of class `b` passes through a virtual base-specifier:
`b` is a virtual base class of `d` or a base class of one, a transitively virtual base class
([class.mi]/4), for [expr.static.cast]/2, /10. -/
def View.transitivelyVirtual (v : View) (d b : ClassId) : Bool :=
  (v.subs d b).any (·.virt.isSome)

/-- The greater of two accesses: public over protected over private over none. -/
def more : Option Access → Option Access → Option Access
  | some .pub, _ | _, some .pub => some .pub
  | some .prot, _ | _, some .prot => some .prot
  | some .priv, _ | _, some .priv => some .priv
  | none, none => none

/-- [class.paths]/1: the access of a declaration reached by several paths is that of the path that
gives most access. -/
def best (as : List (Option Access)) : Option Access := as.foldr more none

/-- The access of a member declared in class `decl` with access `acc` as a member of class `x`,
which is `decl` or derived from it: public, protected, private, or `none` where it is not
accessible as a member of `x`; through each base-specifier by /1, and of the paths through the
several base classes the one that gives most access ([class.paths]/1). -/
def View.memberAs (v : View) (decl : ClassId) (acc : Access) : Nat → ClassId → Option Access
  | 0, _ => none
  | fuel + 1, x =>
    if x == decl then some acc
    else best ((v.bases x).map fun (b, spec) => inherit (v.memberAs decl acc fuel b) spec)

/-- The access of an invented public member of the base class subobject reached from class `d` by the
path of base-specifiers `p`, as a member of `d` ([class.access.base]/1, through each base-specifier):
`some .pub` when every base-specifier on the path is public; `none` where it is not accessible. -/
def View.pathAccess (v : View) : ClassId → List Nat → Option Access
  | _, [] => some .pub
  | d, k :: p => match (v.bases d)[k]? with
    | some (b, spec) => inherit (v.pathAccess b p) spec
    | none => none

/-- The access of the base class subobject `s` of an object of class `d`: that of the path of
base-specifiers to it that gives most access ([class.paths]/1), a virtual base class subobject being
reached by every path to its virtual base class ([class.mi]/6; MODEL.md 14 [I]). `s` is a public base
class subobject of `d` ([expr.dynamic.cast]/9) when it is `some .pub`. -/
def View.subAccess (v : View) (d : ClassId) (s : Sub) : Option Access :=
  best (((v.paths 1000 d (v.classOf d s)).filter (v.subOf d · == s)).map (v.pathAccess d))

/-- The proper base classes of `n` derived from `b`: the classes `S` of /4's last condition. -/
def View.between (v : View) (n b : ClassId) : List ClassId :=
  ((v.closure n).drop 1).filter fun s => s != b && v.derived s b

/-- [class.access.base]/4: the base class `b` of `n` is accessible at `R` if an invented public
member of `b` would be a public member of `n`; or `R` occurs in a direct member of `n` and it would
be a private or protected one; or `R` occurs in a direct member of a class `P` derived from `n`
and it would be a private or protected member of `P`; or there is a class `S` with `b` a base of
`S` accessible at `R` and `S` a base of `n` accessible at `R`. A class is accessible as itself. -/
def View.baseAccessible (v : View) : Nat → ClassId → ClassId → Bool
  | 0, _, _ => false
  | fuel + 1, b, n =>
    let inv (x : ClassId) := v.memberAs b .pub 1000 x
    let nonPublic (a : Option Access) := a == some .priv || a == some .prot
    b == n || v.any ||
    inv n == some .pub ||
    (v.isIn n && nonPublic (inv n)) ||
    v.inMember.any (fun p => v.derived p n && nonPublic (inv p)) ||
    (v.between n b).any fun s => v.baseAccessible fuel b s && v.baseAccessible fuel s n

/-- [class.access.base]/5: a member declared in class `decl` with access `acc` is accessible at
`R` when designated in class `n` (`decl` or a class derived from it) if, as a member of `n`, it is
public; or private and `R` occurs in a direct member of `n`; or protected and `R` occurs in a
direct member of `n` or in a member of a class `P` derived from `n` of which it is a member; or
there is a base class `B` of `n` accessible at `R` in which, designated, it is accessible (`decl`
or a base class of `n` derived from it). -/
def View.memberAccessible (v : View) (decl : ClassId) (acc : Access) : Nat → ClassId → Bool
  | 0, _ => false
  | fuel + 1, n =>
    let a := v.memberAs decl acc 1000 n
    v.any || a == some .pub ||
    (a == some .priv && v.isIn n) ||
    (a == some .prot && (v.isIn n || v.inMember.any fun p => v.derived p n && (v.memberAs decl acc 1000 p).isSome)) ||
    (v.between n decl ++ (if n == decl then [] else [decl])).any fun b =>
      v.baseAccessible 1000 b n && v.memberAccessible decl acc fuel b

/-- [class.protected]/1: a non-static member that is a protected member of its designating class
`n`, named with an object expression of class `obj`, needs a class `C` of which `R` occurs in a
direct member, of which it is a member, such that `obj` is `C` or derived from `C`. -/
def View.protectedOk (v : View) (decl : ClassId) (acc : Access) (n obj : ClassId) : Bool :=
  v.any || v.memberAs decl acc 1000 n != some .prot ||
  v.inMember.any fun c => (v.memberAs decl acc 1000 c).isSome && (obj == c || v.derived obj c)

end Cxx.Access
