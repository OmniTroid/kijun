import Cxx.Syntax.Ast
import Cxx.Target
/-! Properties of types and the standard conversions among integer types.
[basic.fundamental], [conv.rank], [conv.prom], [expr.arith.conv] -/
namespace Cxx

def Basic.isInteger : Basic → Bool
  | .void | .float | .double | .longDouble | .nullptrT => false
  | _ => true

/-- The standard floating-point types, [basic.fundamental]/12. -/
def Basic.isFloating : Basic → Bool
  | .float | .double | .longDouble => true
  | _ => false

/-- Arithmetic types, [basic.fundamental]/14. -/
def Basic.isArith (b : Basic) : Bool := b.isInteger || b.isFloating

/-- Floating-point conversion rank, [conv.rank]/2: `long double` above `double` above
`float`, whatever their formats. -/
def Basic.floatRank : Basic → Nat
  | .float => 1 | .double => 2 | .longDouble => 3 | _ => 0

/-- The format of a floating-point type (implementation-defined, [basic.fundamental]/12).
Policy (target): `float` is binary32, `double` binary64, `long double` as the target says. -/
def Basic.format (t : Target) : Basic → FloatFormat
  | .float => .binary32
  | .longDouble => t.longDouble
  | _ => .binary64

/-- Width in bits ([basic.fundamental], implementation-defined). -/
def Basic.bits (t : Target) : Basic → Nat
  | .bool | .char | .schar | .uchar | .char8 => 8
  | .short | .ushort | .char16 => 16
  | .int | .uint => t.intBits
  | .char32 => 32
  | .wchar => t.wcharBits
  | .long | .ulong => t.longBits
  | .llong | .ullong => t.llongBits
  | _ => 0

def Basic.isSigned (t : Target) : Basic → Bool
  | .schar | .short | .int | .long | .llong => true
  | .char => t.charSigned
  | .wchar => t.wcharSigned
  | _ => false

/-- Range of representable values. -/
def Basic.minVal (t : Target) (b : Basic) : Int :=
  if b == .bool then 0 else if b.isSigned t then -(2 ^ (b.bits t - 1) : Int) else 0

def Basic.maxVal (t : Target) (b : Basic) : Int :=
  if b == .bool then 1
  else if b.isSigned t then (2 ^ (b.bits t - 1) : Int) - 1 else (2 ^ b.bits t : Int) - 1

def Basic.represents (t : Target) (b : Basic) (v : Int) : Bool := b.minVal t ≤ v && v ≤ b.maxVal t

/-- Integer conversion rank, [conv.rank]/1. -/
def Basic.rank : Basic → Nat
  | .bool => 0
  | .char | .schar | .uchar | .char8 => 1
  | .short | .ushort | .char16 => 2
  | .int | .uint | .char32 | .wchar => 3
  | .long | .ulong => 4
  | .llong | .ullong => 5
  | _ => 0

def Basic.toUnsigned : Basic → Basic
  | .int => .uint | .long => .ulong | .llong => .ullong | b => b

/-- Integral promotion, [conv.prom]. -/
def promote (t : Target) (b : Basic) : Basic :=
  let allFit (to : Basic) : Bool := to.represents t (b.minVal t) && to.represents t (b.maxVal t)
  match b with
  | .bool => .int
  | .char8 | .char16 | .char32 | .wchar =>
    ([Basic.int, .uint, .long, .ulong, .llong, .ullong].find? allFit).getD b
  | _ =>
    if b.rank < Basic.int.rank then (if allFit .int then .int else .uint) else b

/-- Usual arithmetic conversions for two integer types, [expr.arith.conv]/1.5. -/
def usualArith (t : Target) (a b : Basic) : Basic :=
  let a := promote t a
  let b := promote t b
  if a == b then a
  else if a.isSigned t == b.isSigned t then (if a.rank ≥ b.rank then a else b)
  else
    let (s, u) := if a.isSigned t then (a, b) else (b, a)
    if u.rank ≥ s.rank then u
    else if s.represents t (u.maxVal t) then s
    else s.toUnsigned

/-- The common type of the usual arithmetic conversions, [expr.arith.conv]/1. With a
floating operand: the floating type of the higher floating-point conversion rank; the
ranks of the standard floating-point types are ordered ([conv.rank]/2). -/
def usualArithAll (t : Target) (a b : Basic) : Basic :=
  if a.isFloating || b.isFloating then
    if a == b then a
    else if !a.isFloating then b
    else if !b.isFloating then a
    else if a.floatRank ≥ b.floatRank then a else b
  else usualArith t a b

/-- Integral conversion, [conv.integral]: the unique value congruent modulo 2^N. -/
def convertInt (t : Target) (to : Basic) (v : Int) : Int :=
  if to == .bool then (if v == 0 then 0 else 1)      -- [conv.bool]
  else
    let m : Int := 2 ^ to.bits t
    let r := v.emod m
    if to.isSigned t && r ≥ m / 2 then r - m else r

def Basic.name : Basic → String
  | .void => "void" | .bool => "bool" | .char => "char" | .schar => "signed char"
  | .uchar => "unsigned char" | .short => "short" | .ushort => "unsigned short" | .int => "int"
  | .uint => "unsigned int" | .long => "long" | .ulong => "unsigned long" | .llong => "long long"
  | .ullong => "unsigned long long" | .wchar => "wchar_t" | .char8 => "char8_t"
  | .char16 => "char16_t" | .char32 => "char32_t" | .float => "float" | .double => "double"
  | .longDouble => "long double" | .nullptrT => "std::nullptr_t"

def Ty.isPtr : Ty → Bool
  | .ptr _ _ => true
  | _ => false

def Ty.isArith : Ty → Bool
  | .basic b => b.isArith
  | _ => false

def Ty.describe : Ty → String
  | .basic b => b.name
  -- S92: a pointer or reference to a function type, `int(*)(int)`, `int(&)(int)` ([dcl.ptr], [dcl.ref], [dcl.fct])
  | .ptr _ (.func r ps cl rc) => (if rc then "const " else "") ++ r.describe ++ "(*)(" ++ describeList ps ++ ")" ++ (if cl then " extern \"C\"" else "")
  | .ref _ (.func r ps cl rc) rv => (if rc then "const " else "") ++ r.describe ++ (if rv then "(&&)(" else "(&)(") ++ describeList ps ++ ")" ++ (if cl then " extern \"C\"" else "")
  | .ptr c t => t.describe ++ (if c then " const" else "") ++ "*"
  | .array _ t n => t.describe ++ s!"[{n}]"
  | .ref c t rv => t.describe ++ (if c then " const" else "") ++ (if rv then "&&" else "&")
  | .enumT _ => "enum"
  | .classT _ => "class"
  | .memPtr _ c t => t.describe ++ (if c then " const" else "") ++ " C::*"
  | .func r ps cl rc => (if rc then "const " else "") ++ r.describe ++ "(" ++ describeList ps ++ ")" ++ (if cl then " extern \"C\"" else "")
where
  describeList : List Ty → String
    | [] => ""
    | [t] => t.describe
    | t :: ts => t.describe ++ ", " ++ describeList ts

/-! ### Object layout, [class.mem.general]/7, /24; [basic.align]; [expr.sizeof] -/

/-- The layout of a complete class. -/
structure ClassLayout where
  id : Lookup.ClassId
  /-- The types of the non-static data members, in declaration order. -/
  members : List Ty
  offsets : List Nat
  size : Nat
  align : Nat
  /-- The type of each scalar of an object of the class, in order: one cell each. -/
  cells : List Ty
  /-- [class.prop]/2. -/
  standardLayout : Bool
  /-- The width of each member that is a bit-field ([class.bit]/1). -/
  widths : List (Option Nat) := []
  /-- For each cell that is a bit-field: its width, and the cell that stands for its memory
  location, the maximal run of adjacent bit-fields of nonzero width ([intro.memory]/3), counted
  from the first cell of the object. -/
  bits : List (Option (Nat × Nat)) := []
  /-- A union ([class.union.general]): its members overlap at offset 0, and its first cell is
  not a scalar but the record of which member is active (/2), of the union's own type. -/
  isUnion : Bool := false
  /-- Its first members are base class subobjects ([class.derived.general]/2), `bases` of them. -/
  hasBase : Bool := false
  bases : Nat := 0
  /-- Its primary base class (Itanium C++ ABI 2.4 I), by its index among the bases: the first
  dynamic one of a dynamic class, at offset 0, whose virtual table pointer it shares. -/
  primary : Option Nat := none
  /-- Empty in the sense of the Itanium C++ ABI: no non-static data member, no unnamed bit-field of
  nonzero width, and no base class that is not empty. -/
  empty : Bool := false
  /-- POD for the purpose of layout (the target's rule, see `Elab`), and the data size: where the
  members of a class derived from it may start, its size if it is POD, else the end of its data. -/
  pod : Bool := true
  dsize : Nat := 0
  /-- The empty class subobjects of an object of the class, the object itself first if it is empty:
  their offsets and classes. Two of one class are not placed at one address ([intro.object]/10). -/
  empties : List (Nat × Lookup.ClassId) := []
  /-- A dynamic class in the sense of the Itanium C++ ABI: polymorphic ([class.virtual]/1), or with a
  virtual base class. -/
  dynamic : Bool := false
  /-- It has a virtual table pointer of its own, at offset 0: a dynamic class without a primary base,
  whose base class, if any, is not dynamic. Its first cell is not a scalar but the record of the
  dynamic type of the object (MODEL.md 14), of the class's own type, as a union's first cell records
  its active member; a dynamic class with a primary base shares that base's, which is at its own
  first cell too. -/
  vptr : Bool := false
  /-- The indices of its bases (among `bases`) that are virtual base classes ([class.mi]/4): their
  members are places in the paths of a conversion only, as an object of the class holds no
  subobject of them in its non-virtual part; a path through one goes to the virtual base class
  subobject of the most derived object (`Layouts.canon`). -/
  virtualBases : List Nat := []
  /-- Its virtual base classes, direct and indirect, in inheritance graph order (Itanium C++ ABI 2.4,
  preorder, each once): an object of the class that is a most derived object has a subobject of each,
  shared by all its subobjects that have it as a virtual base class ([class.mi]/6), at index
  `members.length + j` of the paths from it, at offset `vbaseOffsets[j]`. -/
  vbases : List Lookup.ClassId := []
  vbaseOffsets : List Nat := []
  /-- Of `cells` and `bits`, the last `vcells` are those of the virtual base class subobjects of a most
  derived object, and of `empties` likewise the last `vempties`: an object of the class that is a base
  class subobject has only the others, its non-virtual part. -/
  vcells : Nat := 0
  vempties : Nat := 0
  /-- The alignment of its non-virtual part (Itanium nvalign), which a base class subobject has; its
  size is `dsize` (nvsize). -/
  nvalign : Nat := 0
  /-- Its primary base class if that is a virtual base class (Itanium C++ ABI 2.4 I-2b: a nearly empty
  one), placed at offset 0 with its non-virtual part. -/
  primaryV : Option Lookup.ClassId := none
  /-- Nearly empty (Itanium C++ ABI 1.1): dynamic, with no data except its virtual table pointer and its
  virtual bases; in the subset, a dynamic class whose non-virtual size is that of a pointer. -/
  nearlyEmpty : Bool := false
  /-- The indices among `members` of its non-static data members of a const-qualified type or of an array type
  of const elements ([basic.type.qualifier]/1, /3): const objects in every object of the class, whose const
  semantics the machine applies ([dcl.type.cv]/4, `Eval.constInEffect`). -/
  constMembers : List Nat := []
  /-- S68: an implicit-lifetime class ([class.prop]/8: an aggregate whose destructor is not user-provided, or a class with at
  least one trivial eligible constructor and a trivial, non-deleted destructor; `Elab.ClassInfo.implicitLifetime`), whose
  objects implicit object creation can create ([intro.object]/13, [basic.types.general]/8; `Eval.createsAlive`). -/
  implicitLifetime : Bool := false
  /-- S74: for each member, the bit within the byte at its offset (`offsets`) at which it starts if it is a bit-field (`widths`;
  `fieldStep` places it at a bit, its offset the byte of its first bit), 0 for every other member; none given (`[]`, a union's,
  whose bit-fields start at bit 0 of offset 0) reads as 0. The storage walks of the machine's reuse of storage read it
  (`Eval.overlapObjs`: the bytes a bit-field occupies in part, [intro.memory]/3, [intro.object]/8). -/
  bitShifts : List Nat := []
  /-- S81: an aggregate ([dcl.init.aggr]/1; `Elab.ClassInfo.aggregate`): the machine's zero-initialization before an aggregate
  initialization (`Eval.trickPad`) leaves its padding as it was, which [dcl.init.aggr] does not zero-initialize, but zeroes that of
  a class that is not one, value-initialized from `{}` ([dcl.init.general]/9). -/
  aggregate : Bool := false

namespace ClassLayout
/-- The cells of a base class subobject of the class, its non-virtual part. -/
def nvCells (c : ClassLayout) : List Ty := c.cells.take (c.cells.length - c.vcells)
def nvBits (c : ClassLayout) : List (Option (Nat × Nat)) := c.bits.take (c.bits.length - c.vcells)
def nvEmpties (c : ClassLayout) : List (Nat × Lookup.ClassId) := c.empties.take (c.empties.length - c.vempties)
/-- The alignment of a base class subobject of the class. -/
def nvAlign (c : ClassLayout) : Nat := if c.vbases.isEmpty then c.align else c.nvalign
/-- Member `k` is the place of a virtual base class among the bases. -/
def isVirtualSlot (c : ClassLayout) (k : Nat) : Bool := k < c.bases && c.virtualBases.contains k
end ClassLayout

/-- What layout and the machine need to know of a program's enumerations and classes. -/
structure Layouts where
  enums : List (Lookup.EnumId × Basic) := []
  classes : List ClassLayout := []

namespace Layouts
def cls? (L : Layouts) (id : Lookup.ClassId) : Option ClassLayout := L.classes.find? (·.id == id)

/-- Size and alignment. A class has the layout computed at its definition; an enumeration
those of its underlying type ([dcl.enum]/9); a reference member is laid out as a pointer
([class.mem.general]/7). Policy (target, [basic.align]/1): a scalar is aligned to its size. -/
def sizeAlign (t : Target) (L : Layouts) : Ty → Nat × Nat
  | .basic .nullptrT => (8, 8)
  | .basic b =>
    let s := if b.isFloating then (b.format t).width / 8 else b.bits t / 8
    (s, max s 1)
  | .ptr .. | .ref .. => (8, 8)
  -- policy (target, Itanium C++ ABI): a pointer to data member is a ptrdiff_t offset
  | .memPtr .. => (8, 8)
  | .array _ e n => let (s, a) := sizeAlign t L e; (n * s, a)
  | .enumT id =>
    let b := (L.enums.lookup id).getD .int
    (b.bits t / 8, b.bits t / 8)
  | .classT id => match L.cls? id with
    | some c => (c.size, c.align)
    | none => (0, 1)
  | .func .. => (0, 1)

/-- The number of scalars (cells) of an object. -/
def cellCount (L : Layouts) : Ty → Nat
  | .array _ e n => n * cellCount L e
  | .classT id => ((L.cls? id).map (·.cells.length)).getD 0
  | _ => 1

/-- The type of each cell of an object. -/
def cellTypes (L : Layouts) : Ty → List Ty
  | .array _ e n => (List.replicate n (cellTypes L e)).flatten
  | .classT id => ((L.cls? id).map (·.cells)).getD []
  | t => [t]

/-- The cells of member `k` (of type `t`) of an object of class `c`: of a base class subobject its
non-virtual part (`ClassLayout.nvCells`), of the place of a virtual base class none. -/
def memberCells (L : Layouts) (c : ClassLayout) (k : Nat) (t : Ty) : List Ty :=
  if k < c.bases then
    if c.isVirtualSlot k then [] else match t with
      | .classT b => ((L.cls? b).map (·.nvCells)).getD []
      | _ => []
  else L.cellTypes t

/-- For each cell of an object: its width and memory location if it is a bit-field, as in
`ClassLayout.bits`, counted from the object's first cell. -/
def cellBits (L : Layouts) : Ty → List (Option (Nat × Nat))
  | .array _ e n =>
    let one := cellBits L e
    (List.range n).flatMap fun i => one.map (·.map fun (w, r) => (w, r + i * cellCount L e))
  | .classT id => ((L.cls? id).map (·.bits)).getD []
  | _ => [none]

/-- For each cell of an object: whether it is part of a union object (its record of the active
member included), whose copy copies the object representation ([class.copy.ctor]/16,
[class.copy.assign]/13). -/
def cellVariantS (L : Layouts) : Nat → Bool → Ty → List Bool
  | 0, _, _ => []
  | fuel + 1, _, .array _ e n => (List.replicate n (cellVariantS L fuel false e)).flatten
  | fuel + 1, nv, .classT id => match L.cls? id with
    | some c => if c.isUnion then List.replicate c.cells.length true
      else (if c.vptr then [false] else []) ++ (c.members.zipIdx.map fun (t, k) =>
          if k < c.bases then (if c.isVirtualSlot k then [] else cellVariantS L fuel true t)
          else cellVariantS L fuel false t).flatten ++
        -- a most derived object's virtual base class subobjects, after its non-virtual part
        (if nv then [] else (c.vbases.map fun v => cellVariantS L fuel true (.classT v)).flatten)
    | none => []
  | _ + 1, _, _ => [false]

/-- For each cell of an object that is a most derived object: whether it is part of a union object. -/
def cellVariant (L : Layouts) (fuel : Nat) (t : Ty) : List Bool := cellVariantS L fuel false t

/-- The empty class subobjects of an object of the type, by offset and class (`ClassLayout.empties`). -/
def emptiesOf (t : Target) (L : Layouts) : Ty → List (Nat × Lookup.ClassId)
  | .classT id => ((L.cls? id).map (·.empties)).getD []
  | .array _ e n =>
    let one := L.emptiesOf t e
    let sz := (L.sizeAlign t e).1
    if one.isEmpty then [] else (List.range n).flatMap fun i => one.map fun (o, c) => (o + i * sz, c)
  | _ => []

/-- The type of the subobject at `path`: array indices and member indices, and after a class's members
the indices of the virtual base class subobjects of a most derived object of it (`ClassLayout.vbases`). -/
def typeAt (L : Layouts) : Ty → List Nat → Ty
  | .array _ t _, _ :: rest => typeAt L t rest
  | .classT id, k :: rest =>
    match L.cls? id with
    | some c =>
      if k < c.members.length then typeAt L (c.members.getD k (.basic .void)) rest
      else match c.vbases[k - c.members.length]? with
        | some v => typeAt L (.classT v) rest
        | none => .basic .void
    | none => .classT id
  | t, _ => t

/-- The number of cells of a base class subobject of class `v`. -/
def nvCellCount (L : Layouts) (v : Lookup.ClassId) : Nat := ((L.cls? v).map (·.nvCells.length)).getD 0

/-- Index of the first cell of the subobject at `path`: a base class subobject has the cells of its
non-virtual part, and a most derived object's virtual base class subobjects follow its non-virtual
part. -/
def cellIndex (L : Layouts) : Ty → List Nat → Nat
  | .array _ t _, i :: rest => i * cellCount L t + cellIndex L t rest
  | .classT id, k :: rest =>
    match L.cls? id with
    | some c =>
      if k < c.members.length then
        (if c.isUnion || c.vptr then 1 else 0) + ((c.members.zipIdx.take k).map fun (t, i) => (L.memberCells c i t).length).sum +
          cellIndex L (c.members.getD k (.basic .void)) rest
      else
        let j := k - c.members.length
        c.nvCells.length + ((c.vbases.take j).map L.nvCellCount).sum + cellIndex L (.classT (c.vbases.getD j id)) rest
    | none => 0
  | _, _ => 0

/-- The paths of the subobjects of an object of class `id` that have a virtual table pointer of their
own (`ClassLayout.vptr`), the object itself first if it has one, then those in each base class
subobject in order: each one's first cell records the dynamic type of a part of the object
(MODEL.md 14). -/
def owners (L : Layouts) : Nat → Lookup.ClassId → List (List Nat)
  | 0, _ => []
  | fuel + 1, id => match L.cls? id with
    | some c => (if c.vptr then [[]] else []) ++
        ((c.members.take c.bases).zipIdx.flatMap fun (t, k) => match t with
          | .classT b => if c.isVirtualSlot k then [] else (owners L fuel b).map (k :: ·)
          | _ => [])
    | none => []

/-- Those of an object of class `id` that is a most derived object: of its non-virtual part
(`owners`), then of each virtual base class subobject, in the order of `ClassLayout.vbases`. -/
def ownersComplete (L : Layouts) (id : Lookup.ClassId) : List (List Nat) :=
  owners L 1000 id ++ match L.cls? id with
    | some c => c.vbases.zipIdx.flatMap fun (v, j) => (owners L 1000 v).map ((c.members.length + j) :: ·)
    | none => []

/-- Those of the virtual base class subobjects of an object of class `id` that is a base class
subobject, by their paths from it through the index of each virtual base class after its members, which
`canon` takes to the virtual base class subobject of the most derived object. -/
def ownersVirtual (L : Layouts) (id : Lookup.ClassId) : List (List Nat) :=
  (ownersComplete L id).drop (owners L 1000 id).length

/-- The most derived objects of dynamic classes within an object of type `ty` that is a most derived object, or (`nv`) within
the non-virtual part of a base class subobject (S56): each by its path and its class, the object itself first, then those
within its subobjects in the order of their cells (base class subobjects, members, array elements, a most derived object's
virtual base class subobjects). A base class subobject is part of the most derived object containing it ([intro.object]/6),
so it is none itself; a member subobject and an array element are. Those within unions are not given (`dynInUnion`). After a
completed construction each such object's records of the dynamic type (`ownersComplete`) hold its class: the records the
constant mode writes for an object whose construction it did not run (`Eval.dynRecords`). -/
def dynObjsS (L : Layouts) : Nat → Bool → Ty → List (List Nat × Lookup.ClassId)
  | 0, _, _ => []
  | fuel + 1, _, .array _ e n => (List.range n).flatMap fun i => (dynObjsS L fuel false e).map fun (p, k) => (i :: p, k)
  | fuel + 1, nv, .classT id => match L.cls? id with
    | some c =>
      if c.isUnion then [] else
      (if c.dynamic && !nv then [([], id)] else []) ++
      (c.members.zipIdx.flatMap fun (t, k) =>
        if c.isVirtualSlot k then [] else (dynObjsS L fuel (decide (k < c.bases)) t).map fun (p, x) => (k :: p, x)) ++
      (if nv then [] else c.vbases.zipIdx.flatMap fun (v, j) =>
        (dynObjsS L fuel true (.classT v)).map fun (p, x) => ((c.members.length + j) :: p, x))
    | none => []
  | _ + 1, _, _ => []

def dynObjs (L : Layouts) (ty : Ty) : List (List Nat × Lookup.ClassId) := dynObjsS L 1000 false ty

/-- S60: `dynObjsS` with the active members of the unions within the object given, `act q` the member active in the union at
the path `q` from the object (`none`: no member active): within a union, those of its active member, a member subobject
([class.union.general]/2: only the active member is within its lifetime, so only its records hold its dynamic type), none
for a union without an active member. Equal to `dynObjsS` for a type without dynamic objects within unions
(`Formal/VariantSpecial.lean`, `dynObjsA_eq`). -/
def dynObjsA (L : Layouts) (act : List Nat → Option Nat) : Nat → Bool → Ty → List (List Nat × Lookup.ClassId)
  | 0, _, _ => []
  | fuel + 1, _, .array _ e n => (List.range n).flatMap fun i =>
      (dynObjsA L (fun q => act (i :: q)) fuel false e).map fun (p, k) => (i :: p, k)
  | fuel + 1, nv, .classT id => match L.cls? id with
    | some c =>
      if c.isUnion then match act [] with
        | some k => match c.members[k]? with
          | some t => (dynObjsA L (fun q => act (k :: q)) fuel false t).map fun (p, x) => (k :: p, x)
          | none => []
        | none => []
      else
      (if c.dynamic && !nv then [([], id)] else []) ++
      (c.members.zipIdx.flatMap fun (t, k) =>
        if c.isVirtualSlot k then [] else
          (dynObjsA L (fun q => act (k :: q)) fuel (decide (k < c.bases)) t).map fun (p, x) => (k :: p, x)) ++
      (if nv then [] else c.vbases.zipIdx.flatMap fun (v, j) =>
        (dynObjsA L (fun q => act ((c.members.length + j) :: q)) fuel true (.classT v)).map fun (p, x) =>
          ((c.members.length + j) :: p, x))
    | none => []
  | _ + 1, _, _ => []

def dynObjsActive (L : Layouts) (act : List Nat → Option Nat) (ty : Ty) : List (List Nat × Lookup.ClassId) :=
  dynObjsA L act 1000 false ty

/-- Whether an object of the type has a union with a member that is or has an object of a dynamic class (S56): the records
of the dynamic type of an active member `dynObjs` does not give (S60: `dynObjsA` does). `dynAny` also looks through virtual
base classes (S60), which no class that is not dynamic has (`ClassLayout.dynamic`), so that changes nothing. -/
def dynInUnion (L : Layouts) : Nat → Ty → Bool
  | 0, _ => true
  | fuel + 1, .array _ e _ => dynInUnion L fuel e
  | fuel + 1, .classT id => match L.cls? id with
    | some c =>
      if c.isUnion then c.members.any (dynAny L fuel) else (c.members ++ c.vbases.map Ty.classT).any (dynInUnion L fuel)
    | none => true
  | _ + 1, _ => false
where
  dynAny (L : Layouts) : Nat → Ty → Bool
    | 0, _ => true
    | fuel + 1, .array _ e _ => dynAny L fuel e
    | fuel + 1, .classT id => match L.cls? id with
      | some c => c.dynamic || (c.members ++ c.vbases.map Ty.classT).any (dynAny L fuel)
      | none => true
    | _ + 1, _ => false

/-- The path from an object of a dynamic class `id` to the subobject whose first cell records its
dynamic type: down its primary bases (Itanium C++ ABI 2.4, which share its virtual table pointer)
to the one with a pointer of its own. -/
def recordPath (L : Layouts) : Nat → Lookup.ClassId → List Nat
  | 0, _ => []
  | fuel + 1, id => match L.cls? id with
    | some c =>
      if c.vptr then []
      else match c.primary with
        | some k => match c.members[k]? with
          | some (.classT b) => k :: recordPath L fuel b
          | _ => []
        | none => []
    | none => []

/-- Offset in bytes of the subobject at `path`. -/
def offsetOf (t : Target) (L : Layouts) : Ty → List Nat → Nat
  | .array _ e _, i :: rest => i * (sizeAlign t L e).1 + offsetOf t L e rest
  | .classT id, k :: rest =>
    match L.cls? id with
    | some c =>
      if k < c.members.length then c.offsets.getD k 0 + offsetOf t L (c.members.getD k (.basic .void)) rest
      else
        let j := k - c.members.length
        c.vbaseOffsets.getD j 0 + offsetOf t L (.classT (c.vbases.getD j id)) rest
    | none => 0
  | _, _ => 0

/-- The canonical path of the subobject at `path` of an object of type `root` (MODEL.md 14, [I]): a
step through the place of a virtual base class among a class's bases, or through the index of one of
its virtual base classes after its members, from a subobject that is a base class subobject or a most
derived object, goes to that virtual base class subobject of the most derived object containing it
([class.mi]/6, [intro.object]/6), the index of the virtual base class after the most derived object's
members. A member subobject and an array element are most derived objects; a base class subobject is
part of the most derived object containing its derived class's. Every other step is kept. Without
virtual base classes every path is canonical. -/
def canon (L : Layouts) (root : Ty) (path : List Nat) : List Nat :=
  go root path [] [] root
where
  /-- `ty` is the type at `pre`, a part of the most derived object at `md` of type `mdTy`. -/
  go : Ty → List Nat → List Nat → List Nat → Ty → List Nat
    | _, [], pre, _, _ => pre
    | .array _ e _, i :: rest, pre, _, _ => go e rest (pre ++ [i]) (pre ++ [i]) e
    | .classT id, k :: rest, pre, md, mdTy =>
      match L.cls? id with
      | some c =>
        let virt : Option Lookup.ClassId :=
          if c.isVirtualSlot k then (match c.members[k]? with | some (.classT v) => some v | _ => none)
          else if k ≥ c.members.length then c.vbases[k - c.members.length]?
          else none
        match virt with
        | some v =>
          match mdTy with
          | .classT m => match L.cls? m with
            | some mc => match mc.vbases.idxOf? v with
              | some j => go (.classT v) rest (md ++ [mc.members.length + j]) md mdTy
              | none => pre ++ k :: rest
            | none => pre ++ k :: rest
          | _ => pre ++ k :: rest
        | none =>
          let t := c.members.getD k (.basic .void)
          if k < c.bases then go t rest (pre ++ [k]) md mdTy
          else go t rest (pre ++ [k]) (pre ++ [k]) t
      | none => pre ++ k :: rest
    | _, rest, pre, _, _ => pre ++ rest

/-- Some class of the program has a virtual base class: paths may need `canon`. -/
def anyVirtual (L : Layouts) : Bool := L.classes.any (!·.vbases.isEmpty)

/-- The width and the type of the bit-field at `path` in an object of type `ty` (through the elements of arrays and
the subobjects of classes, base class subobjects first, as `cellTypes` counts them), if the path's last step is a
bit-field member ([class.bit]/1); none otherwise. -/
def bitFieldAt (L : Layouts) : Ty → List Nat → Option (Nat × Ty)
  | .array _ et _, _ :: rest => bitFieldAt L et rest
  | .classT c, [k] => do
    let cl ← L.cls? c
    let w ← (cl.widths[k]?).join
    let mt ← cl.members[k]?
    some (w, mt)
  | .classT c, k :: rest => do
    let cl ← L.cls? c
    let mt ← cl.members[k]?
    bitFieldAt L mt rest
  | _, _ => none
/-- Whether step `k` from the subobject at `pre` of an object of type `root` goes to a base class subobject: by a
base-specifier, or to the place after the members of a virtual base class subobject of a most derived object (its
canonical path, `canon`). Moved from the machine (S50), which calls it, so constant evaluation finds most derived
objects as the machine does. -/
def baseStepAt (L : Layouts) (root : Ty) (pre : List Nat) (k : Nat) : Bool :=
  match L.typeAt root pre with
  | .classT id => match L.cls? id with
    | some c => k < c.bases || k ≥ c.members.length
    | none => false
  | _ => false

/-- The object of which the subobject at `p` is a base class subobject and which is not one itself, the most derived
object containing it ([intro.object]/6): a complete object, a member subobject or an array element, whose base class
subobjects form the lattice `p` is in (S50: moved from the machine, which calls it). -/
def latticeRoot (L : Layouts) (root : Ty) (p : List Nat) : List Nat :=
  let rec up : Nat → List Nat → List Nat
    | 0, p => p
    | f + 1, p => match p.reverse with
      | k :: rpre => if L.baseStepAt root rpre.reverse k then up f rpre.reverse else p
      | [] => p
  up p.length p

/-- The unions an access to the object at `path` of an object of type `root` goes through: for
each, the path of the union object and the member the path continues into (S57: moved from the machine, which calls it,
for constant evaluation's records of the active members of unions, `Elab.unionMarks`). -/
def unionSteps (L : Layouts) (root : Ty) (pre : List Nat) : List Nat → List (List Nat × Nat)
  | [] => []
  | k :: rest =>
    (match L.typeAt root pre with
     | .classT id => if ((L.cls? id).map (·.isUnion)).getD false then [(pre, k)] else []
     | _ => []) ++ unionSteps L root (pre ++ [k]) rest

/-- S57: whether the subobject at `path` of an object of type `root` is a union. -/
def isUnionAt (L : Layouts) (root : Ty) (path : List Nat) : Bool :=
  match L.typeAt root path with
  | .classT id => ((L.cls? id).map (·.isUnion)).getD false
  | _ => false
end Layouts

/-- [I] The value of a bit-field of width `w` and type `ty` that a store gives it
([expr.assign]/4, [dcl.init.general]/15.9, implementation-defined when it cannot represent the
value): the value modulo `2^w`, in the range of a signed or unsigned integer type of width `w`
with the signedness of the bit-field's type, as Clang and GCC do (also in their constant
evaluators). The machine's stores (`Eval.storeVal`) and constant evaluation's writes
(`Elab.bitVals`, S49) both apply it. -/
def bitValue (t : Target) (L : Layouts) (ty : Ty) (w : Nat) (v : Int) : Int :=
  let b := match ty with
    | .basic b => b
    | .enumT id => (L.enums.lookup id).getD .int
    | _ => .int
  if b == .bool || w == 0 then v
  else
    -- S82: a bit-field wider than its type holds its type's values, the extra bits padding bits ([class.bit]/1); its value is
    -- reduced at the width of its type (`Layouts.valueWidth`, MODEL.md 14's [I] extended)
    let w := min w (b.bits t)
    let m : Int := 2 ^ w
    let r := v.emod m
    if b.isSigned t && r ≥ m / 2 then r - m else r

def alignUp (x a : Nat) : Nat := if a == 0 then x else (x + a - 1) / a * a

/-- S82: the width of the type of a bit-field of type `ty` ([basic.fundamental]/1, /2; of an enumeration its underlying type's,
[class.bit]/1; `bool`'s that of its underlying type, MODEL.md 14's S82 [I], docs/UNCLEAR.md), 0 for a type that is neither. -/
def Layouts.fieldTypeBits (t : Target) (L : Layouts) : Ty → Nat
  | .basic b => b.bits t
  | .enumT id => ((L.enums.lookup id).getD .int).bits t
  | _ => 0

/-- S82: the number of bits of a bit-field of type `ty` and width `w` that hold its value ([class.bit]/1: "If the width of a
bit-field is larger than the width of the bit-field's type ..., the extra bits are padding bits"): the smaller of `w` and the width
of its type (`fieldTypeBits`; `w` for a type without one). -/
def Layouts.valueWidth (t : Target) (L : Layouts) (ty : Ty) (w : Nat) : Nat :=
  let b := L.fieldTypeBits t ty
  if b == 0 then w else min w b

/-- S82: the alignment of the type T' of the Itanium C++ ABI 2.4 II for a bit-field of width `w` wider than the size of its type in
bits: the largest integral type with `sizeof(T')*8 ≤ w`, of the subset's (`long long`, `long`, `int`, `short`, `signed char`; a
128-bit integer type, which the implementations choose differently, never: `Elab.wideLimit` stops before, DESIGN.md component 1). -/
def wideAlign (t : Target) (L : Layouts) (w : Nat) : Nat :=
  match ([Basic.llong, .long, .int, .short, .schar].find? fun b => 8 * (L.sizeAlign t (.basic b)).1 ≤ w) with
  | some b => (L.sizeAlign t (.basic b)).2
  | none => 1

/-- S77: the strictest alignment the implementation supports, in every context (DESIGN.md component 1): the alignment values
([basic.align]/4) are the powers of two up to it, extended ones ([basic.align]/3) included, for variables with static, thread,
automatic and dynamic storage duration, class data members and classes alike ([dcl.align]/2, [basic.align]/9). 2^28, the largest
GCC 16 accepts for an object with static storage duration on x86-64 ELF ("exceeds object file maximum 268435456"); Clang 21
accepts more, and both accept it in every context (probed by S77). -/
def maxAlignment : Nat := 268435456

/-- S77: whether an alignment `a` is a new-extended alignment ([basic.align]/3: greater than `__STDCPP_DEFAULT_NEW_ALIGNMENT__`, the
policy's default new alignment, 16, DESIGN.md component 1; `Eval.defaultNewAlignment`). -/
def newExtended (a : Nat) : Bool := a > 16

/-- S77: whether `v` is an alignment value of the implementation ([basic.align]/4: "Every alignment value shall be a non-negative
integral power of two"; `maxAlignment`). -/
def alignmentValue (v : Int) : Bool :=
  v > 0 && v ≤ maxAlignment && (v.toNat &&& (v.toNat - 1)) == 0

/-- A non-static data member or an unnamed bit-field, for layout: its type, its width if it
is a bit-field ([class.bit]/1), and whether it is named, a member (/2). -/
structure Field where
  ty : Ty
  width : Option Nat := none
  named : Bool := true
  /-- S77: the alignment its alignment-specifiers give it ([dcl.align]/4), 0 for none: a member that is not a bit-field (/1) is
  placed at an offset aligned to the larger of its type's alignment and this, which the class's alignment covers (Itanium C++ ABI
  2.4, with `alignas` as Clang and GCC apply it, MODEL.md 10). -/
  align : Nat := 0

/-- The offset at or after `o`, in steps of `a`, where an object whose empty class subobjects are
`mine` has none at the address of one of `placed` of the same class: Itanium C++ ABI, the
placement of a member whose type has empty subobjects. -/
def avoidEmpty (placed mine : List (Nat × Lookup.ClassId)) (a : Nat) : Nat → Nat → Nat
  | 0, o => o
  | fuel + 1, o =>
    if mine.any (fun (m, c) => placed.contains (o + m, c)) then avoidEmpty placed mine a fuel (o + a) else o

/-- One field placed after the others, in bits: (end so far, alignment so far, the byte offset of
each member, the empty class subobjects placed so far). Policy (target, the Itanium C++ ABI with
the psABI of x86-64 Linux and of arm64 Darwin, which agree here; [class.bit]/1,
implementation-defined): a member that is not a bit-field starts at the next byte aligned for it
where none of its empty class subobjects would be at the address of another of the same class;
a bit-field of width `w` and type `T` starts at the next bit, or at the next boundary of the
alignment of `T` if it would otherwise cross one, and a named one gives the class at least the
alignment of `T`; an unnamed bit-field of width zero moves the next field to the next such
boundary. A bit-field's offset is that of the byte its first bit is in. S82 (the ABI's case `sizeof(T)*8 < n`, MODEL.md 10's S82
[D]): a bit-field of width `w` wider than its type's size in bits, named or unnamed, starts at the next boundary of the alignment of
T' (`wideAlign`) and gives the class at least that alignment, as Clang and GCC lay it out on x86-64 Linux and arm64 Darwin (probed
by S82). -/
def fieldStep (t : Target) (L : Layouts) (acc : Nat × Nat × List Nat × List (Nat × Lookup.ClassId)) (f : Field) :
    Nat × Nat × List Nat × List (Nat × Lookup.ClassId) :=
  let (cur, al, offs, emp) := acc
  let (s, a) := L.sizeAlign t f.ty
  -- S77: a member's alignment-specifiers ([dcl.align]/4; 0 for none, so `max a 0` is its type's)
  let a := max a f.align
  match f.width with
  | none =>
    let mine := L.emptiesOf t f.ty
    let o := avoidEmpty emp mine a (emp.length + 1) (alignUp ((cur + 7) / 8) a)
    ((o + s) * 8, max al a, offs ++ [o], emp ++ mine.map fun (m, c) => (o + m, c))
  | some 0 => (alignUp cur (8 * a), al, offs, emp)
  | some w =>
    if 8 * s < w then
      let a' := wideAlign t L w
      let start := alignUp cur (8 * a')
      (start + w, max al a', if f.named then offs ++ [start / 8] else offs, emp)
    else
    let start := if cur / (8 * a) == (cur + w - 1) / (8 * a) then cur else alignUp cur (8 * a)
    (start + w, if f.named then max al a else al, if f.named then offs ++ [start / 8] else offs, emp)

/-- S74: `fieldStep` with, for each named field, the bit within its first byte at which it starts (`ClassLayout.bitShifts`):
`fieldStep`'s start of a bit-field of nonzero width modulo 8, 0 for a member that is not a bit-field (it starts at a byte). -/
def shiftStep (t : Target) (L : Layouts)
    (acc : (Nat × Nat × List Nat × List (Nat × Lookup.ClassId)) × List Nat) (f : Field) :
    (Nat × Nat × List Nat × List (Nat × Lookup.ClassId)) × List Nat :=
  let (fa, sh) := acc
  let cur := fa.1
  let u := 8 * (L.sizeAlign t f.ty).2
  let sh := match f.width with
    | none => if f.named then sh ++ [0] else sh
    | some 0 => sh
    | some w =>
      if !f.named then sh
      -- S82: a bit-field wider than its type's size starts at a boundary of T''s alignment, a byte
      else if 8 * (L.sizeAlign t f.ty).1 < w then sh ++ [0]
      else sh ++ [(if cur / u == (cur + w - 1) / u then cur else alignUp cur u) % 8]
  (fieldStep t L fa f, sh)

/-- The bit-field records of the cells of the members (`ClassLayout.bits`): (the cells so far,
the cell standing for the run of bit-fields in progress, if one is, and whether one is). -/
def bitsStep (L : Layouts) (acc : List (Option (Nat × Nat)) × Option Nat × Bool) (f : Field) :
    List (Option (Nat × Nat)) × Option Nat × Bool :=
  let (cells, rep, inRun) := acc
  match f.width with
  | none =>
    let base := cells.length
    (cells ++ (L.cellBits f.ty).map (·.map fun (w, r) => (w, r + base)), none, false)
  | some 0 => (cells, none, false)
  | some w =>
    if !f.named then (cells, if inRun then rep else none, true)
    else
      let r := if inRun then rep.getD cells.length else cells.length
      (cells ++ [some (w, r)], some r, true)

/-- One base class placed after those before it (Itanium C++ ABI 2.4 II): (the data size so far,
the alignment so far, the size so far, the empty class subobjects placed so far, and the offset of
each base placed, by its index). A base that is not empty goes at the data size, aligned for it,
moved on by its alignment while one of its empty class subobjects would be at the address of
another of the same class, and extends the data size to its end, its non-virtual size (`dsize`,
which for a class that is POD for the purpose of layout is its size); an empty base goes at offset
0 unless that conflicts so, and then as one that is not empty, and extends neither. -/
def baseStep (L : Layouts) (acc : Nat × Nat × Nat × List (Nat × Lookup.ClassId) × List (Nat × Nat)) (kb : Nat × Lookup.ClassId) :
    Nat × Nat × Nat × List (Nat × Lookup.ClassId) × List (Nat × Nat) :=
  let (ds, al, sz, emp, offs) := acc
  match L.cls? kb.2 with
  | none => acc
  | some b =>
    -- a base class subobject has the non-virtual part of its class: nvsize (`dsize`), nvalign and its
    -- empty subobjects there
    let bEmp := b.nvEmpties
    let conflicts (o : Nat) := bEmp.any fun (m, c) => emp.contains (o + m, c)
    let o := if b.empty && !conflicts 0 then 0 else avoidEmpty emp bEmp b.nvAlign (emp.length + 1) (alignUp ds b.nvAlign)
    let emp := emp ++ bEmp.map fun (m, c) => (o + m, c)
    if b.empty then (ds, max al b.nvAlign, max sz (o + b.size), emp, offs ++ [(kb.1, o)])
    else (o + b.dsize, max al b.nvAlign, max sz (o + b.dsize), emp, offs ++ [(kb.1, o)])

/-- The classes of the base class subobjects of an object of class `id`, each class once: those the
layouts of its bases give, depth first. -/
def Layouts.baseClasses (L : Layouts) : Nat → Lookup.ClassId → List Lookup.ClassId
  | 0, _ => []
  | fuel + 1, id => match L.cls? id with
    | some c => ((c.members.take c.bases).flatMap fun t => match t with
        | .classT b => b :: baseClasses L fuel b
        | _ => []).eraseDups
    | none => []

/-- The primary base class of a class, by its layout: the class of its non-virtual primary base, or
its virtual one. -/
def Layouts.primaryOf (L : Layouts) (id : Lookup.ClassId) : Option Lookup.ClassId :=
  match L.cls? id with
  | some c => match c.primary with
    | some k => match c.members[k]? with
      | some (.classT b) => some b
      | _ => c.primaryV
    | none => c.primaryV
  | none => none

/-- The subobjects of an object of class `x` in inheritance graph order (Itanium C++ ABI 2.4,
preorder, from `x` to its bases in the order of their base-specifiers, each virtual base class once,
those of `seen` not again): each by its class, the virtual base class whose subobject holds it (none
for the non-virtual part of the most derived object) and its offset in that subobject. -/
def Layouts.graphOrder (L : Layouts) : Nat → Lookup.ClassId → Option Lookup.ClassId → Nat → List Lookup.ClassId →
    List (Lookup.ClassId × Option Lookup.ClassId × Nat) × List Lookup.ClassId
  | 0, _, _, _, seen => ([], seen)
  | fuel + 1, x, cont, off, seen => match L.cls? x with
    | none => ([], seen)
    | some c =>
      (c.members.take c.bases).zipIdx.foldl (fun (acc : List (Lookup.ClassId × Option Lookup.ClassId × Nat) × List Lookup.ClassId) (t, k) =>
        match t with
        | .classT b =>
          if c.isVirtualSlot k then
            if acc.2.contains b then acc
            else let (r, seen) := graphOrder L fuel b (some b) 0 (acc.2 ++ [b]); (acc.1 ++ r, seen)
          else let (r, seen) := graphOrder L fuel b cont (off + c.offsets.getD k 0) acc.2; (acc.1 ++ r, seen)
        | _ => acc) ([(x, cont, off)], seen)

/-- The non-virtual part of the layout of a class (`classLayout`): its virtual base classes in
inheritance graph order, whether it is dynamic, its primary base (non-virtual, by its index, or
virtual), whether it has a virtual table pointer of its own, the data size, alignment and size after
its non-virtual bases and members, the offsets of its bases and members, its empty class subobjects. -/
structure NVPart where
  vbases : List Lookup.ClassId
  dynamic : Bool
  primary : Option Nat
  primaryV : Option Lookup.ClassId
  vptr : Bool
  /-- after the members: the end in bits, the alignment, the empty class subobjects -/
  fin : Nat
  al : Nat
  emp : List (Nat × Lookup.ClassId)
  /-- the size after the bases, and the offsets of the bases and of the members -/
  sz : Nat
  baseOffs : List Nat
  offs : List Nat
  /-- S74: the bit within its first byte at which each named field starts (`ClassLayout.bitShifts`) -/
  shifts : List Nat

/-- [class.mi]/4, /6: the virtual base classes, direct and indirect, of a class with the direct bases
`bases`, those of `virtualBases` virtual, in inheritance graph order (`ClassLayout.vbases`). -/
def Layouts.vbasesOf (L : Layouts) (bases : List Lookup.ClassId) (virtualBases : List Nat) : List Lookup.ClassId :=
  (bases.zipIdx.flatMap fun (b, k) => (if virtualBases.contains k then [b] else []) ++ ((L.cls? b).map (·.vbases)).getD []).eraseDups

/-- The class of the subobject at the path of non-virtual base-specifiers `p` from an object of class `c`. -/
def Layouts.baseClassAt (L : Layouts) : Nat → Lookup.ClassId → List Nat → Lookup.ClassId
  | 0, c, _ => c
  | _, c, [] => c
  | fuel + 1, c, k :: p => match (L.cls? c).bind (·.members[k]?) with
    | some (.classT b) => L.baseClassAt fuel b p
    | _ => c

def nvPart (t : Target) (L : Layouts) (fields : List Field) (bases : List Lookup.ClassId) (dynamic : Bool)
    (virtualBases : List Nat) : NVPart :=
  let isV (k : Nat) : Bool := virtualBases.contains k
  let nvIdx := (List.range bases.length).filter (!isV ·)
  -- [class.mi]/4, /6: its virtual base classes, direct and indirect, in inheritance graph order
  let vbases : List Lookup.ClassId := L.vbasesOf bases virtualBases
  let dynamic := dynamic || !vbases.isEmpty
  let primary := if dynamic then nvIdx.find? fun k => (((bases[k]?).bind L.cls?).map (·.dynamic)).getD false else none
  -- I-2b: the primary bases of its base classes, and the nearly empty virtual base classes
  let indirect := ((bases.flatMap fun b => b :: L.baseClasses 1000 b).eraseDups).filterMap L.primaryOf
  let nearly := vbases.filter fun v => ((L.cls? v).map (·.nearlyEmpty)).getD false
  let primaryV : Option Lookup.ClassId :=
    if dynamic && primary.isNone then
      match nearly.find? (!indirect.contains ·) with
      | some v => some v
      | none => nearly.head?
    else none
  let vptr := dynamic && primary.isNone
  let order := primary.toList ++ nvIdx.filter (some · != primary)
  let pEmpties := match primaryV.bind L.cls? with
    | some p => p.nvEmpties
    | none => []
  let start : Nat × Nat × Nat × List (Nat × Lookup.ClassId) × List (Nat × Nat) :=
    if vptr then (8, 8, 8, pEmpties, []) else (0, 1, 0, [], [])
  let b := (order.filterMap fun k => (bases[k]?).map (k, ·)).foldl (baseStep L) start
  let f := fields.foldl (fieldStep t L) (b.1 * 8, b.2.1, [], b.2.2.2.1)
  { vbases := vbases, dynamic := dynamic, primary := primary, primaryV := primaryV, vptr := vptr,
    fin := f.1, al := f.2.1, emp := f.2.2.2, sz := b.2.2.1,
    shifts := (fields.foldl (shiftStep t L) ((b.1 * 8, b.2.1, [], b.2.2.2.1), [])).2,
    baseOffs := (List.range bases.length).map fun k => (b.2.2.2.2.lookup k).getD 0, offs := f.2.2.1 }

/-- III: the virtual base class subobjects of a most derived object of class `id`, after its non-virtual
part `n` (non-virtual size `nv`): one that is the primary base of a subobject before it in inheritance
graph order is at that subobject's address, the others placed in inheritance graph order as
non-virtual bases. The alignment and size of the object, and the offset of each. -/
def vbaseAlloc (L : Layouts) (id : Lookup.ClassId) (bases : List Lookup.ClassId) (virtualBases : List Nat)
    (n : NVPart) (nv : Nat) : Nat × Nat × List Nat :=
  let isV (k : Nat) : Bool := virtualBases.contains k
  let top : List (Lookup.ClassId × Option Lookup.ClassId × Nat) :=
    (bases.zipIdx.foldl (fun (acc : List (Lookup.ClassId × Option Lookup.ClassId × Nat) × List Lookup.ClassId) (b, k) =>
      if isV k then
        if acc.2.contains b then acc
        else let r := L.graphOrder 1000 b (some b) 0 (acc.2 ++ [b]); (acc.1 ++ r.1, r.2)
      else let r := L.graphOrder 1000 b none (n.baseOffs.getD k 0) acc.2; (acc.1 ++ r.1, r.2))
      ([(id, none, 0)], [])).1
  let primaryIn (x : Lookup.ClassId) : Option Lookup.ClassId := if x == id then n.primaryV else (L.cls? x).bind (·.primaryV)
  let holder (v : Lookup.ClassId) : Option (Option Lookup.ClassId × Nat) :=
    (top.find? fun (x, _, _) => primaryIn x == some v).map fun (_, c, o) => (c, o)
  let alloc := n.vbases.zipIdx.filter fun (v, _) => (holder v).isNone
  let r := (alloc.map fun (v, j) => (j, v)).foldl (baseStep L) ((n.fin + 7) / 8, n.al, nv, n.emp, [])
  let rec place : Nat → Lookup.ClassId → Nat
    | 0, _ => 0
    | fuel + 1, v => match holder v with
      | some (none, o) => o
      | some (some w, o) => place fuel w + o
      | none => match n.vbases.idxOf? v with
        | some j => (r.2.2.2.2.lookup j).getD 0
        | none => 0
  (r.2.1, r.2.2.1, n.vbases.map (place 1000))

/-- The layout of a class from its direct base classes, in the order of their base-specifiers, those
of `virtualBases` virtual ([class.mi]/4), and its non-static data members and unnamed bit-fields, in
declaration order ([class.mem.general]/24, [class.bit]/1); the size is rounded up to the alignment,
and a class without members has size 1 ([class.pre]/7, note; [expr.sizeof]/2). Policy (target, the
Itanium C++ ABI 2.4, implementation-defined: the order of base class subobjects is unspecified,
[class.derived.general]/5, and when an object has zero size implementation-defined,
[intro.object]/10): a `dynamic` class (polymorphic, or with a virtual base class) whose first dynamic
non-virtual base, its primary base, shares that base's virtual table pointer, and a dynamic class
without one has a pointer of its own at offset 0 (size and alignment 8), which a nearly empty virtual
base class chosen as its primary base shares (I-2b: the first in inheritance graph order that is not
the primary base of another of its base classes, else the first); the primary base goes first, at
offset 0, then the other non-virtual bases in declaration order (`baseStep`): an empty base takes no
space and goes at offset 0 unless a subobject of its type is already there, and one that is not
empty at the data size so far, so in the tail padding of a base before it that is not POD for the
purpose of layout; then the members, from the data size. That is the non-virtual part, which a base
class subobject of the class has (nvsize, nvalign). A most derived object has its virtual base class
subobjects after it, in inheritance graph order (`ClassLayout.vbases`): each placed as a non-virtual
base, except one that is the primary base of a subobject before it in inheritance graph order, which
shares that subobject's address (III). The class's size covers all of them. -/
def classLayout (t : Target) (L : Layouts) (id : Lookup.ClassId) (fields : List Field) (standardLayout : Bool)
    (bases : List Lookup.ClassId := []) (pod : Bool := true) (dynamic : Bool := false)
    (virtualBases : List Nat := []) (classAlign : Nat := 0) : ClassLayout :=
  let isV (k : Nat) : Bool := virtualBases.contains k
  let n := nvPart t L fields bases dynamic virtualBases
  let named := fields.filter (·.named)
  let baseTy : List Ty := bases.map .classT
  let members := baseTy ++ named.map (·.ty)
  let empty := !n.dynamic && named.isEmpty && fields.all (·.width == some 0) &&
    bases.all fun b => ((L.cls? b).map (·.empty)).getD true
  let nv := max ((n.fin + 7) / 8) n.sz
  let va := vbaseAlloc L id bases virtualBases n nv
  let vbaseOffsets := va.2.2
  -- S77: the class's own alignment-specifiers (`classAlign`, 0 for none) raise its alignment, nvalign included, and so its size,
  -- rounded up to it; its data size and non-virtual size stay (a base class subobject's tail padding is reused as before), as Clang
  -- and GCC lay them out (MODEL.md 10)
  let al := max 1 (max va.1 classAlign)
  let size := alignUp (max va.2.1 1) al
  let nvCellsOf (b : Lookup.ClassId) : List Ty := ((L.cls? b).map (·.nvCells)).getD []
  let nvCells := (if n.vptr then [.classT id] else []) ++
    (bases.zipIdx.flatMap fun (b, k) => if isV k then [] else nvCellsOf b) ++ (named.map (L.cellTypes ·.ty)).flatten
  let vcellsL := n.vbases.flatMap nvCellsOf
  let baseBits : List (Option (Nat × Nat)) := bases.zipIdx.foldl (fun acc (b, k) =>
    if isV k then acc
    else acc ++ ((((L.cls? b).map (·.nvBits)).getD []).map (·.map fun (w, r) => (w, r + acc.length))))
    (if n.vptr then [none] else [])
  let nvBitsL := (fields.foldl (bitsStep L) (baseBits, none, false)).1
  let vbitsL := (n.vbases.foldl (fun acc v =>
    acc ++ ((((L.cls? v).map (·.nvBits)).getD []).map (·.map fun (w, r) => (w, r + nvBitsL.length + acc.length)))) [])
  let nvEmp := (if empty then [(0, id)] else []) ++ n.emp
  let vEmp := (n.vbases.zip vbaseOffsets).flatMap fun (v, o) =>
    (((L.cls? v).map (·.nvEmpties)).getD []).map fun (m, c) => (o + m, c)
  { id := id, members := members, offsets := n.baseOffs ++ n.offs,
    size := size, align := al,
    cells := nvCells ++ vcellsL, standardLayout := standardLayout,
    widths := baseTy.map (fun _ => none) ++ named.map (·.width),
    bits := nvBitsL ++ vbitsL,
    hasBase := !bases.isEmpty, bases := bases.length, primary := n.primary, empty := empty, pod := pod,
    dsize := if pod then size else nv,
    empties := nvEmp ++ vEmp, dynamic := n.dynamic, vptr := n.vptr,
    virtualBases := virtualBases, vbases := n.vbases, vbaseOffsets := vbaseOffsets, vcells := vcellsL.length,
    vempties := vEmp.length, nvalign := max n.al classAlign, primaryV := n.primaryV,
    nearlyEmpty := n.dynamic && (if pod then size else nv) == 8,
    bitShifts := baseTy.map (fun _ => 0) ++ n.shifts }

/-- The layout of a union ([class.union.general]/3): each member allocated as if it were the
sole member of a class, all at offset 0; the size the largest of theirs rounded up to the
largest alignment, as `classLayout` gives for one field. Its first cell records the active
member, then come the cells of each member in turn, each bit-field a memory location of its
own. -/
def unionLayout (t : Target) (L : Layouts) (id : Lookup.ClassId) (fields : List Field) (standardLayout : Bool)
    (classAlign : Nat := 0) : ClassLayout :=
  let sole := fields.map fun f => classLayout t L id [f] standardLayout
  let named := fields.filter (·.named)
  let members := named.map (·.ty)
  -- S77: and the union's own alignment-specifiers
  let al := max ((sole.map (·.align)).foldl max 1) classAlign
  let sz := ((fields.zip sole).map fun (f, c) => match f.width with
      | some w => (w + 7) / 8
      | none => c.size).foldl max 1
  let rec bits (acc : List (Option (Nat × Nat))) : List Field → List (Option (Nat × Nat))
    | [] => acc
    | f :: fs =>
      if !f.named then bits acc fs
      else match f.width with
        | some w => bits (acc ++ [some (w, acc.length)]) fs
        | none => bits (acc ++ (L.cellBits f.ty).map (·.map fun (w, r) => (w, r + acc.length))) fs
  { id := id, members := members, offsets := members.map fun _ => 0, size := alignUp sz al, align := al,
    cells := .classT id :: (members.map (L.cellTypes ·)).flatten, standardLayout := standardLayout,
    widths := named.map (·.width), bits := bits [none] fields, isUnion := true,
    empties := named.flatMap fun f => L.emptiesOf t f.ty }

end Cxx
