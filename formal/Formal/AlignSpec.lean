import Cxx.Eval.Const
import Cxx.Syntax.Parser
/-! Alignment-specifiers (S77; [dcl.attr.grammar]/1, [dcl.align], [basic.align], Itanium C++ ABI 2.4; MODEL.md 10 and the S77 [D]s).
The cheap properties:

- The parser's result on tokens without `alignas` is S76's: `alignsAt_none`, `alignSpecs_none` (no alignment-specifier, the tokens
  unchanged), `skipAligns_none`, and `startsClassDef_old`, `isClassFwd_old`, `startsUnnamedBase_old`, `isAliasDecl_old` (the shapes of
  class-heads, `class-key identifier ;` and alias-declarations as S76 recognized them, S76's definitions copied); `withAligns_nil`,
  `leadNone_nil` (a declaration without alignment-specifiers at its start: every declarator as before, no new error).
- The alignment-specifier paths consume exactly the specifiers: `alignsAt_nil_same` (an empty result leaves the tokens as they are),
  `alignSpecs_alignas_cons` (at `alignas`, a successful parse gives at least one specifier).
- Without alignment-specifiers the layout is S76's (`Types.lean`'s definitions before S77 copied as `S76.*`): `fieldStep_noAlign`,
  `shiftStep_noAlign`, `nvPart_noAlign`, `classLayout_noAlign`, `unionLayout_noAlign`, for fields whose `Field.align` is 0 and no
  `classAlign`, stated over every argument (S82: and no bit-field wider than its type's size in bits, `hn`).
- Semantic analysis: `alignOfSpecs_nil` (no specifier, no alignment), `alignVar_none` (a variable without alignment-specifiers, not a
  static data member declared with them, leaves the environment unchanged), `alignFwd_nil`.
- The machine: `Formal/CastLife.lean`'s `storageBaseAlign_old` restated for allocations without `Alloc.declAlign`. -/
namespace Cxx

/-! S76's layout, copied (`Field.align` ignored, `classAlign` absent). -/

def S76.fieldStep (t : Target) (L : Layouts) (acc : Nat × Nat × List Nat × List (Nat × Lookup.ClassId)) (f : Field) :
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

def S76.shiftStep (t : Target) (L : Layouts)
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
      else sh ++ [(if cur / u == (cur + w - 1) / u then cur else alignUp cur u) % 8]
  (S76.fieldStep t L fa f, sh)

def S76.nvPart (t : Target) (L : Layouts) (fields : List Field) (bases : List Lookup.ClassId) (dynamic : Bool)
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
  let f := fields.foldl (S76.fieldStep t L) (b.1 * 8, b.2.1, [], b.2.2.2.1)
  { vbases := vbases, dynamic := dynamic, primary := primary, primaryV := primaryV, vptr := vptr,
    fin := f.1, al := f.2.1, emp := f.2.2.2, sz := b.2.2.1,
    shifts := (fields.foldl (S76.shiftStep t L) ((b.1 * 8, b.2.1, [], b.2.2.2.1), [])).2,
    baseOffs := (List.range bases.length).map fun k => (b.2.2.2.2.lookup k).getD 0, offs := f.2.2.1 }

def S76.classLayout (t : Target) (L : Layouts) (id : Lookup.ClassId) (fields : List Field) (standardLayout : Bool)
    (bases : List Lookup.ClassId := []) (pod : Bool := true) (dynamic : Bool := false)
    (virtualBases : List Nat := []) : ClassLayout :=
  let isV (k : Nat) : Bool := virtualBases.contains k
  let n := S76.nvPart t L fields bases dynamic virtualBases
  let named := fields.filter (·.named)
  let baseTy : List Ty := bases.map .classT
  let members := baseTy ++ named.map (·.ty)
  let empty := !n.dynamic && named.isEmpty && fields.all (·.width == some 0) &&
    bases.all fun b => ((L.cls? b).map (·.empty)).getD true
  let nv := max ((n.fin + 7) / 8) n.sz
  let va := vbaseAlloc L id bases virtualBases n nv
  let vbaseOffsets := va.2.2
  let al := max 1 va.1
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
    vempties := vEmp.length, nvalign := n.al, primaryV := n.primaryV,
    nearlyEmpty := n.dynamic && (if pod then size else nv) == 8,
    bitShifts := baseTy.map (fun _ => 0) ++ n.shifts }

def S76.unionLayout (t : Target) (L : Layouts) (id : Lookup.ClassId) (fields : List Field) (standardLayout : Bool) : ClassLayout :=
  let sole := fields.map fun f => S76.classLayout t L id [f] standardLayout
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


/-! The layout without alignment-specifiers. -/

theorem fieldStep_noAlign (t : Target) (L : Layouts) (acc : Nat × Nat × List Nat × List (Nat × Lookup.ClassId)) (f : Field)
    (h : f.align = 0) (hn : ∀ w, f.width = some w → w ≤ 8 * (L.sizeAlign t f.ty).1) : fieldStep t L acc f = S76.fieldStep t L acc f := by
  obtain ⟨cur, al, offs, emp⟩ := acc
  obtain ⟨ty, width, named, align⟩ := f
  simp only at h
  subst h
  cases width with
  | none => simp only [fieldStep, S76.fieldStep, Nat.max_zero]
  | some w =>
    have hw : ¬ (8 * (L.sizeAlign t ty).1 < w) := by have := hn w rfl; simp only at this; omega
    cases w <;> simp only [fieldStep, S76.fieldStep, Nat.max_zero, hw, ↓reduceIte]

theorem foldl_fieldStep_noAlign (t : Target) (L : Layouts) : ∀ (fs : List Field) (acc : Nat × Nat × List Nat × List (Nat × Lookup.ClassId)),
    (∀ f ∈ fs, f.align = 0) → (∀ f ∈ fs, ∀ w, f.width = some w → w ≤ 8 * (L.sizeAlign t f.ty).1) →
      fs.foldl (fieldStep t L) acc = fs.foldl (S76.fieldStep t L) acc
  | [], _, _, _ => rfl
  | f :: fs, acc, h, hn => by
    simp only [List.foldl]
    rw [fieldStep_noAlign t L acc f (h f (by simp)) (hn f (by simp))]
    exact foldl_fieldStep_noAlign t L fs _ (fun g hg => h g (by simp [hg])) (fun g hg => hn g (by simp [hg]))

theorem shiftStep_noAlign (t : Target) (L : Layouts) (acc : (Nat × Nat × List Nat × List (Nat × Lookup.ClassId)) × List Nat)
    (f : Field) (h : f.align = 0) (hn : ∀ w, f.width = some w → w ≤ 8 * (L.sizeAlign t f.ty).1) : shiftStep t L acc f = S76.shiftStep t L acc f := by
  obtain ⟨fa, sh⟩ := acc
  have e := fieldStep_noAlign t L fa f h hn
  obtain ⟨ty, width, named, align⟩ := f
  simp only at h
  subst h
  cases width with
  | none => simp only [shiftStep, S76.shiftStep, e]
  | some w =>
    have hw : ¬ (8 * (L.sizeAlign t ty).1 < w) := by have := hn w rfl; simp only at this; omega
    cases w <;> simp only [shiftStep, S76.shiftStep, e, hw, ↓reduceIte, ite_false]

theorem foldl_shiftStep_noAlign (t : Target) (L : Layouts) : ∀ (fs : List Field) (acc : (Nat × Nat × List Nat × List (Nat × Lookup.ClassId)) × List Nat),
    (∀ f ∈ fs, f.align = 0) → (∀ f ∈ fs, ∀ w, f.width = some w → w ≤ 8 * (L.sizeAlign t f.ty).1) →
      fs.foldl (shiftStep t L) acc = fs.foldl (S76.shiftStep t L) acc
  | [], _, _, _ => rfl
  | f :: fs, acc, h, hn => by
    simp only [List.foldl]
    rw [shiftStep_noAlign t L acc f (h f (by simp)) (hn f (by simp))]
    exact foldl_shiftStep_noAlign t L fs _ (fun g hg => h g (by simp [hg])) (fun g hg => hn g (by simp [hg]))

theorem nvPart_noAlign (t : Target) (L : Layouts) (fields : List Field) (bases : List Lookup.ClassId) (dynamic : Bool)
    (virtualBases : List Nat) (h : ∀ f ∈ fields, f.align = 0) (hn : ∀ f ∈ fields, ∀ w, f.width = some w → w ≤ 8 * (L.sizeAlign t f.ty).1) :
    nvPart t L fields bases dynamic virtualBases = S76.nvPart t L fields bases dynamic virtualBases := by
  simp only [nvPart, S76.nvPart]
  rw [foldl_fieldStep_noAlign t L fields _ h hn, foldl_shiftStep_noAlign t L fields _ h hn]
  rfl

theorem classLayout_noAlign (t : Target) (L : Layouts) (id : Lookup.ClassId) (fields : List Field) (standardLayout : Bool)
    (bases : List Lookup.ClassId) (pod dynamic : Bool) (virtualBases : List Nat) (h : ∀ f ∈ fields, f.align = 0) (hn : ∀ f ∈ fields, ∀ w, f.width = some w → w ≤ 8 * (L.sizeAlign t f.ty).1) :
    classLayout t L id fields standardLayout bases pod dynamic virtualBases 0 =
      S76.classLayout t L id fields standardLayout bases pod dynamic virtualBases := by
  simp only [classLayout, S76.classLayout, Nat.max_zero]
  rw [nvPart_noAlign t L fields bases dynamic virtualBases h hn]

theorem unionLayout_noAlign (t : Target) (L : Layouts) (id : Lookup.ClassId) (fields : List Field) (standardLayout : Bool)
    (h : ∀ f ∈ fields, f.align = 0) (hn : ∀ f ∈ fields, ∀ w, f.width = some w → w ≤ 8 * (L.sizeAlign t f.ty).1) :
    unionLayout t L id fields standardLayout 0 = S76.unionLayout t L id fields standardLayout := by
  have hs : (fields.map fun f => classLayout t L id [f] standardLayout) = fields.map fun f => S76.classLayout t L id [f] standardLayout := by
    apply List.map_congr_left
    intro f hf
    exact classLayout_noAlign t L id [f] standardLayout [] true false [] (by simp [h f hf]) (fun g hg => by simp only [List.mem_singleton] at hg; rw [hg]; exact hn f hf)
  have hb : ∀ (acc : List (Option (Nat × Nat))) (fs : List Field), unionLayout.bits L acc fs = S76.unionLayout.bits L acc fs := by
    intro acc fs
    induction fs generalizing acc with
    | nil => simp [unionLayout.bits, S76.unionLayout.bits]
    | cons f fs ih =>
      simp only [unionLayout.bits, S76.unionLayout.bits]
      split <;> (try split) <;> simp_all
  simp only [unionLayout, S76.unionLayout, Nat.max_zero, hb]
  rw [hs]
  rfl

/-! The parser. -/

namespace Parse
open Cxx.Lex (Token Tok)

/-- S76's shapes, copied: `startsClassDef` and `isClassFwd` with their inner matches named as S77 names them
(`startsClassDef.classHeadShape` is S76's inner match of `startsClassDef` verbatim, `isClassFwd.fwdShape` S76's pattern after the
class-key), `startsUnnamedBase` and `isAliasDecl` verbatim. -/
def S76.startsClassDef : List Token → Bool
  | { tok := .keyword k, .. } :: rest => (k == "struct" || k == "class" || k == "union") && startsClassDef.classHeadShape rest
  | _ => false

def S76.isClassFwd : List Token → Bool
  | _ :: rest => isClassFwd.fwdShape rest
  | _ => false

def S76.startsUnnamedBase : List Token → Bool
  | { tok := .keyword k, .. } :: { tok := .punct ":", .. } :: _ => k == "struct" || k == "class" || k == "union"
  | _ => false

def S76.isAliasDecl : List Token → Bool
  | { tok := .keyword "using", .. } :: { tok := .ident _, .. } :: { tok := .punct "=", .. } :: _ => true
  | _ => false

theorem skipAligns_none (n : Nat) (ts : List Token) (h : isKw "alignas" ts = false) : skipAligns n ts = ts := by
  cases n with
  | zero => simp [skipAligns]
  | succ n =>
    unfold skipAligns
    split
    · rename_i hts
      simp [isKw] at h
    · rfl

theorem alignsAt_none (st : Lookup.State) (ts : List Token) (h : isKw "alignas" ts = false) : alignsAt st ts = .ok ([], ts) := by
  simp [alignsAt, h]; rfl

theorem alignSpecs_none (st : Lookup.State) (n : Nat) (ts : List Token) (h : isKw "alignas" ts = false)
    (h2 : ¬ (isPunct "[" ts = true ∧ isPunct "[" (ts.drop 1) = true)) : alignSpecs st (n + 1) ts = .ok ([], ts) := by
  unfold alignSpecs
  split
  · omega
  · simp [isKw] at h
  · simp [isPunct] at h2
  · rfl

theorem startsClassDef_old (k : Token) (rest : List Token) (h : isKw "alignas" rest = false) :
    startsClassDef (k :: rest) = S76.startsClassDef (k :: rest) := by
  obtain ⟨tok, line, origin⟩ := k
  cases tok <;> simp only [startsClassDef, S76.startsClassDef, skipAligns_none 64 rest h]

theorem isClassFwd_old (k : Token) (rest : List Token) (h : isKw "alignas" rest = false) :
    isClassFwd (k :: rest) = S76.isClassFwd (k :: rest) := by
  simp only [isClassFwd, S76.isClassFwd, skipAligns_none 64 rest h]

theorem startsUnnamedBase_old (k : Token) (rest : List Token) (h : isKw "alignas" rest = false) :
    startsUnnamedBase (k :: rest) = S76.startsUnnamedBase (k :: rest) := by
  obtain ⟨tok, line, origin⟩ := k
  cases tok <;> simp only [startsUnnamedBase, S76.startsUnnamedBase, skipAligns_none 64 rest h]
  rename_i kw
  match rest with
  | [] => simp [isPunct]
  | ⟨t2, l2, o2⟩ :: r =>
    cases t2 <;> simp [isPunct]
    rename_i p
    by_cases hp : p = ":" <;> simp [hp]

theorem isAliasDecl_old (u i t : Token) (rest : List Token) (h : t.tok ≠ .keyword "alignas") :
    isAliasDecl (u :: i :: t :: rest) = S76.isAliasDecl (u :: i :: t :: rest) := by
  obtain ⟨ut, ul, uo⟩ := u
  obtain ⟨it, il, io⟩ := i
  obtain ⟨tt, tl, to⟩ := t
  simp only at h
  cases ut <;> cases it <;> cases tt <;> (try simp_all [isAliasDecl, S76.isAliasDecl]) <;>
    (rename_i k n q
     by_cases hk : k = "using" <;> by_cases hq : q = "=" <;> simp_all [isAliasDecl, S76.isAliasDecl])

theorem withAligns_nil (d : VarDecl) : withAligns [] d = d := by simp [withAligns]

theorem leadNone_nil (ts : List Token) (why : String) : leadNone [] ts why = .ok () := rfl

theorem alignSpecs_alignas_cons (st : Lookup.State) (n : Nat) (t : Token) (rest : List Token) (sp : List AlignSpec) (r : List Token)
    (ht : t.tok = .keyword "alignas") (h : alignSpecs st (n + 1) (t :: rest) = .ok (sp, r)) : sp ≠ [] := by
  obtain ⟨tok, line, origin⟩ := t
  simp at ht
  subst ht
  simp only [alignSpecs, bind, Except.bind, pure, Except.pure] at h
  intro hsp
  subst hsp
  repeat' (first | (split at h) | (simp [fail] at h))

theorem alignsAt_nil_same (st : Lookup.State) (ts r : List Token) (h : alignsAt st ts = .ok ([], r)) : r = ts := by
  unfold alignsAt at h
  split at h
  · rename_i ha
    match ts, ha with
    | t :: rest, ha =>
      have ht : t.tok = .keyword "alignas" := by
        simp [isKw] at ha
        split at ha <;> simp_all
      exact absurd rfl (alignSpecs_alignas_cons st 63 t rest [] r ht h)
  · simp [pure, Except.pure] at h
    exact h.symm

end Parse

/-! Semantic analysis. -/

namespace Elab

theorem alignOfSpecs_nil (env : Env) : env.alignOfSpecs [] = .ok none := rfl

theorem alignFwd_nil (env : Env) (c : Lookup.ClassId) : env.alignFwd c [] = .ok env := rfl

theorem alignVar_none (env : Env) (d : VarDecl) (ty : Ty) (id : Lookup.VarId) (ha : d.aligns = []) (hm : d.member = none) :
    env.alignVar d ty id = .ok env := by
  simp [Env.alignVar, ha, hm]; rfl

end Elab
end Cxx
