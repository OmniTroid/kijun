import Cxx.Syntax.Ast
/-! Accessibility of base classes and of their members ([class.access.base], [class.protected]),
for single non-virtual inheritance: each class has at most one direct base class. The parser uses
these rules for member types and semantic analysis for every other member, each with its own view
of the classes and of the point `R` where a name is used. -/
namespace Cxx.Access
open Cxx.Lookup (ClassId)

/-- What the rules need to know: the direct base class of each class and the access of its
base-specifier ([class.derived.general]/1, [class.access.base]/1, /2); the declared access of a
member in the class that declares it; and the classes of which `R` occurs in a direct member
([class.access.base]/4, /5; the subset has no friends). -/
structure View where
  base : ClassId → Option (ClassId × Access)
  inMember : List ClassId
  /-- Any member can be named at `R` (a declaration whose access is checked again later). -/
  any : Bool := false

def View.isIn (v : View) (c : ClassId) : Bool := v.any || v.inMember.contains c

/-- The classes from `c` up its chain of base classes, `c` first. -/
def View.chain (v : View) : Nat → ClassId → List ClassId
  | 0, _ => []
  | fuel + 1, c => c :: ((v.base c).map fun (b, _) => v.chain fuel b).getD []

/-- `d` is derived, directly or indirectly, from `b` ([class.derived.general]/2). -/
def View.derived (v : View) (d b : ClassId) : Bool := d != b && (v.chain 1000 d).contains b

/-- [class.access.base]/1: a member accessible as `inner` in a base class is accessible as this in
a class derived through a base-specifier with access `spec`; a private member of the base is not
accessible as a member of the derived class at all (`none`, the footnote). -/
def inherit (inner : Option Access) (spec : Access) : Option Access :=
  match inner, spec with
  | some .pub, s => some s
  | some .prot, .pub => some .prot
  | some .prot, s => some s
  | _, _ => none

/-- The access of a member declared in class `decl` with access `acc` as a member of class `x`,
which is `decl` or derived from it: public, protected, private, or `none` where it is not
accessible as a member of `x`. -/
def View.memberAs (v : View) (decl : ClassId) (acc : Access) : Nat → ClassId → Option Access
  | 0, _ => none
  | fuel + 1, x =>
    if x == decl then some acc
    else match v.base x with
      | some (b, spec) => inherit (v.memberAs decl acc fuel b) spec
      | none => none

/-- The bases of `n` strictly before `b` on its chain, from the nearest. -/
def View.between (v : View) (n b : ClassId) : List ClassId :=
  ((v.chain 1000 n).drop 1).takeWhile (· != b)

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
there is a base class `B` of `n` accessible at `R` in which, designated, it is accessible. -/
def View.memberAccessible (v : View) (decl : ClassId) (acc : Access) : Nat → ClassId → Bool
  | 0, _ => false
  | fuel + 1, n =>
    let a := v.memberAs decl acc 1000 n
    v.any || a == some .pub ||
    (a == some .priv && v.isIn n) ||
    (a == some .prot && (v.isIn n || v.inMember.any fun p => v.derived p n && (v.memberAs decl acc 1000 p).isSome)) ||
    (((v.chain 1000 n).drop 1).takeWhile (fun c => c != decl) ++ (if n == decl then [] else [decl])).any fun b =>
      v.baseAccessible 1000 b n && v.memberAccessible decl acc fuel b

/-- [class.protected]/1: a non-static member that is a protected member of its designating class
`n`, named with an object expression of class `obj`, needs a class `C` of which `R` occurs in a
direct member, of which it is a member, such that `obj` is `C` or derived from `C`. -/
def View.protectedOk (v : View) (decl : ClassId) (acc : Access) (n obj : ClassId) : Bool :=
  v.any || v.memberAs decl acc 1000 n != some .prot ||
  v.inMember.any fun c => (v.memberAs decl acc 1000 c).isSome && (obj == c || v.derived obj c)

/-- The number of base class hops from `d` up to `b`, if `b` is `d` or a base class of it. -/
def View.steps (v : View) (d b : ClassId) : Option Nat := (v.chain 1000 d).idxOf? b

end Cxx.Access
