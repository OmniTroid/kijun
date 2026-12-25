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
  | .ptr c t => t.describe ++ (if c then " const" else "") ++ "*"
  | .array _ t n => t.describe ++ s!"[{n}]"
  | .ref c t => t.describe ++ (if c then " const" else "") ++ "&"
  | .enumT _ => "enum"
  | .classT _ => "class"
  | .memPtr _ c t => t.describe ++ (if c then " const" else "") ++ " C::*"
  | .func r _ => r.describe ++ "()"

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
  /-- A dynamic class in the sense of the Itanium C++ ABI: polymorphic ([class.virtual]/1) in the
  subset, which has no virtual base classes. -/
  dynamic : Bool := false
  /-- It has a virtual table pointer of its own, at offset 0: a dynamic class without a primary base,
  whose base class, if any, is not dynamic. Its first cell is not a scalar but the record of the
  dynamic type of the object (MODEL.md 14), of the class's own type, as a union's first cell records
  its active member; a dynamic class with a primary base shares that base's, which is at its own
  first cell too. -/
  vptr : Bool := false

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
def cellVariant (L : Layouts) : Nat → Ty → List Bool
  | 0, _ => []
  | fuel + 1, .array _ e n => (List.replicate n (cellVariant L fuel e)).flatten
  | fuel + 1, .classT id => match L.cls? id with
    | some c => if c.isUnion then List.replicate c.cells.length true
      else (if c.vptr then [false] else []) ++ (c.members.map (cellVariant L fuel)).flatten
    | none => []
  | _ + 1, _ => [false]

/-- The empty class subobjects of an object of the type, by offset and class (`ClassLayout.empties`). -/
def emptiesOf (t : Target) (L : Layouts) : Ty → List (Nat × Lookup.ClassId)
  | .classT id => ((L.cls? id).map (·.empties)).getD []
  | .array _ e n =>
    let one := L.emptiesOf t e
    let sz := (L.sizeAlign t e).1
    if one.isEmpty then [] else (List.range n).flatMap fun i => one.map fun (o, c) => (o + i * sz, c)
  | _ => []

/-- The type of the subobject at `path`: array indices and member indices. -/
def typeAt (L : Layouts) : Ty → List Nat → Ty
  | .array _ t _, _ :: rest => typeAt L t rest
  | .classT id, k :: rest =>
    match L.cls? id with
    | some c => typeAt L (c.members.getD k (.basic .void)) rest
    | none => .classT id
  | t, _ => t

/-- Index of the first cell of the subobject at `path`. -/
def cellIndex (L : Layouts) : Ty → List Nat → Nat
  | .array _ t _, i :: rest => i * cellCount L t + cellIndex L t rest
  | .classT id, k :: rest =>
    match L.cls? id with
    | some c => (if c.isUnion || c.vptr then 1 else 0) + ((c.members.take k).map (cellCount L)).sum +
                  cellIndex L (c.members.getD k (.basic .void)) rest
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
          | .classT b => (owners L fuel b).map (k :: ·)
          | _ => [])
    | none => []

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
    | some c => c.offsets.getD k 0 + offsetOf t L (c.members.getD k (.basic .void)) rest
    | none => 0
  | _, _ => 0
end Layouts

def alignUp (x a : Nat) : Nat := if a == 0 then x else (x + a - 1) / a * a

/-- A non-static data member or an unnamed bit-field, for layout: its type, its width if it
is a bit-field ([class.bit]/1), and whether it is named, a member (/2). -/
structure Field where
  ty : Ty
  width : Option Nat := none
  named : Bool := true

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
boundary. A bit-field's offset is that of the byte its first bit is in. -/
def fieldStep (t : Target) (L : Layouts) (acc : Nat × Nat × List Nat × List (Nat × Lookup.ClassId)) (f : Field) :
    Nat × Nat × List Nat × List (Nat × Lookup.ClassId) :=
  let (cur, al, offs, emp) := acc
  let (s, a) := L.sizeAlign t f.ty
  match f.width with
  | none =>
    let mine := L.emptiesOf t f.ty
    let o := avoidEmpty emp mine a (emp.length + 1) (alignUp ((cur + 7) / 8) a)
    ((o + s) * 8, max al a, offs ++ [o], emp ++ mine.map fun (m, c) => (o + m, c))
  | some 0 => (alignUp cur (8 * a), al, offs, emp)
  | some w =>
    let start := if cur / (8 * a) == (cur + w - 1) / (8 * a) then cur else alignUp cur (8 * a)
    (start + w, if f.named then max al a else al, if f.named then offs ++ [start / 8] else offs, emp)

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
    let conflicts (o : Nat) := b.empties.any fun (m, c) => emp.contains (o + m, c)
    let o := if b.empty && !conflicts 0 then 0 else avoidEmpty emp b.empties b.align (emp.length + 1) (alignUp ds b.align)
    let emp := emp ++ b.empties.map fun (m, c) => (o + m, c)
    if b.empty then (ds, max al b.align, max sz (o + b.size), emp, offs ++ [(kb.1, o)])
    else (o + b.dsize, max al b.align, max sz (o + b.dsize), emp, offs ++ [(kb.1, o)])

/-- The layout of a class from its direct base classes, in the order of their base-specifiers, and
its non-static data members and unnamed bit-fields, in declaration order ([class.mem.general]/24,
[class.bit]/1); the size is rounded up to the alignment, and a class without members has size 1
([class.pre]/7, note; [expr.sizeof]/2). Policy (target, the Itanium C++ ABI 2.4,
implementation-defined: the order of base class subobjects is unspecified,
[class.derived.general]/5, and when an object has zero size implementation-defined,
[intro.object]/10): a `dynamic` class whose first dynamic base, its primary base, shares that
base's virtual table pointer, and a dynamic class without one has a pointer of its own at offset 0
(size and alignment 8); the primary base goes first, at offset 0, then the other bases in
declaration order (`baseStep`): an empty base takes no space and goes at offset 0 unless a
subobject of its type is already there, and one that is not empty at the data size so far, so in
the tail padding of a base before it that is not POD for the purpose of layout; then the members,
from the data size. The class's size covers its base class subobjects'. -/
def classLayout (t : Target) (L : Layouts) (id : Lookup.ClassId) (fields : List Field) (standardLayout : Bool)
    (bases : List Lookup.ClassId := []) (pod : Bool := true) (dynamic : Bool := false) : ClassLayout :=
  let primary := if dynamic then bases.findIdx? fun b => ((L.cls? b).map (·.dynamic)).getD false else none
  let vptr := dynamic && primary.isNone
  let order := primary.toList ++ (List.range bases.length).filter (some · != primary)
  let start : Nat × Nat × Nat × List (Nat × Lookup.ClassId) × List (Nat × Nat) :=
    if vptr then (8, 8, 8, [], []) else (0, 1, 0, [], [])
  let (ds, al0, sz, emp0, boffs) := (order.filterMap fun k => (bases[k]?).map (k, ·)).foldl (baseStep L) start
  let (fin, al, offs, emp) := fields.foldl (fieldStep t L) (ds * 8, al0, [], emp0)
  let named := fields.filter (·.named)
  let baseTy : List Ty := bases.map .classT
  let members := baseTy ++ named.map (·.ty)
  let empty := !dynamic && named.isEmpty && fields.all (·.width == some 0) &&
    bases.all fun b => ((L.cls? b).map (·.empty)).getD true
  let nv := max ((fin + 7) / 8) sz
  let size := alignUp (max nv 1) al
  { id := id, members := members, offsets := (List.range bases.length).map (fun k => (boffs.lookup k).getD 0) ++ offs,
    size := size, align := al,
    cells := (if vptr then [.classT id] else []) ++ (members.map (L.cellTypes ·)).flatten, standardLayout := standardLayout,
    widths := baseTy.map (fun _ => none) ++ named.map (·.width),
    bits := ((baseTy.map fun bt => ({ ty := bt } : Field)) ++ fields).foldl (bitsStep L)
      ((if vptr then [none] else []), none, false) |>.1,
    hasBase := !bases.isEmpty, bases := bases.length, primary := primary, empty := empty, pod := pod,
    dsize := if pod then size else nv,
    empties := (if empty then [(0, id)] else []) ++ emp, dynamic := dynamic, vptr := vptr }

/-- The layout of a union ([class.union.general]/3): each member allocated as if it were the
sole member of a class, all at offset 0; the size the largest of theirs rounded up to the
largest alignment, as `classLayout` gives for one field. Its first cell records the active
member, then come the cells of each member in turn, each bit-field a memory location of its
own. -/
def unionLayout (t : Target) (L : Layouts) (id : Lookup.ClassId) (fields : List Field) (standardLayout : Bool) : ClassLayout :=
  let sole := fields.map fun f => classLayout t L id [f] standardLayout
  let named := fields.filter (·.named)
  let members := named.map (·.ty)
  let al := (sole.map (·.align)).foldl max 1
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
