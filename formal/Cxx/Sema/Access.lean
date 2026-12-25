import Cxx.Syntax.Ast
/-! Accessibility of base classes and of their members ([class.access.base], [class.paths],
[class.protected]), for non-virtual inheritance: each class has a list of direct base classes, and
each occurrence of a class in the lattice of bases is a distinct base class subobject
([class.mi]/4), reached from the derived class by a path of base-specifiers. The parser uses these
rules for member types and semantic analysis for every other member, each with its own view of the
classes and of the point `R` where a name is used. -/
namespace Cxx.Access
open Cxx.Lookup (ClassId)

/-- What the rules need to know: the direct base classes of each class, in the order of their
base-specifiers, with the access of each ([class.derived.general]/1, [class.access.base]/1, /2);
the declared access of a member in the class that declares it; and the classes of which `R` occurs
in a direct member ([class.access.base]/4, /5; the subset has no friends). -/
structure View where
  bases : ClassId → List (ClassId × Access)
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

/-- The path from `d` to its base class subobject of class `b`, if there is exactly one: `b` is `d`
or an unambiguous base class of `d` ([class.member.lookup]/10). -/
def View.path? (v : View) (d b : ClassId) : Option (List Nat) :=
  match v.paths 1000 d b with
  | [p] => some p
  | _ => none

/-- `b` is a base class of `d` of which `d` has more than one base class subobject: an ambiguous
base class ([class.member.lookup]/10, [conv.ptr]/3). -/
def View.ambiguous (v : View) (d b : ClassId) : Bool := (v.paths 1000 d b).length > 1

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
