import Cxx.Eval.Const
/-! Storage reuse over base class subobjects and bit-fields, placement new into a base class subobject, and the array-to-pointer
conversion at a non-allocating call's region (S74; [basic.life]/2, /9, [intro.object]/2, /7, /8, [intro.memory]/3, [class.bit]/3,
[conv.array]/1; MODEL.md 9.1's S74 [D] and [I]). The cheap properties:

- `overlapObjs_plain`, `exactObjs_plain`: on a type whose classes have no base classes and no bit-fields (`plainTy`), the walks
  reached as a complete object, member or element (`Part.obj`) give S69's results (`S69.overlapObjs`, `S69.exactObjs`, copied from
  `11e3b14`), so every region S69 handled is unchanged.
- `exactObjs_extends`, `exactObjs_base`: every path the exact walk gives extends the walk's own, and the walk at a base class
  subobject (`Part.base`) never gives that subobject's path: no object created in a base class subobject's storage is it.
- `partSize_obj`, `partSize_bits`, `partSize_empty_base`: the sizes the walk uses: the type's for `Part.obj`; for a bit-field the bytes
  its bits occupy in part; zero for an empty base class subobject.
- `regionWantedAt_old`, `regionWantedAt_base`: off base class subobjects `regionWanted`'s decision is S69's (`S69.regionWantedAt`);
  at a base class subobject of a live allocation it is a region.
- `decayStart_noView`: a decay at the start of an allocation that is no non-allocating call's region (`Alloc.viewOf` none) is S73's
  (`decayStartAt`, S73's body); `viewDecay_noView`: `viewDecay` changes nothing there. -/
namespace Cxx

namespace Eval

namespace S69

/-- S69's `overlapObjs` (`11e3b14`), for `overlapObjs_plain`. -/
def overlapObjs (t : Target) (L : Layouts) (al : Alloc) (s e : Nat) :
    Nat → List Nat → Ty → Nat → Except String (List RegionObj × Bool)
  | 0, _, _, _ => .error "objects nested too deeply"
  | f + 1, path, ty, off =>
    let sz := (L.sizeAlign t ty).1
    if endedAlong al path then .ok ([], false)
    else if off + sz ≤ s || e ≤ off then .ok ([], true)
    else do
      let kids : List (List Nat × Ty × Nat) × Bool ← match ty with
        | .array _ et n =>
          let es := (L.sizeAlign t et).1
          if es == 0 then pure ([], false) else
          let lo := if s > off then (s - off) / es else 0
          let hi := min n ((e - off + es - 1) / es)
          let inside := (List.range' lo (hi - lo)).map fun i => (path ++ [i], et, off + i * es)
          let outsideN := n - (hi - lo)
          let endedOut := (al.ended.filter fun q => q.length == path.length + 1 && path.isPrefixOf q &&
            (match q.getLast? with | some i => i < lo || i ≥ hi | none => false)).eraseDups.length
          pure (inside, outsideN > endedOut)
        | .classT id =>
          match L.cls? id with
          | none => .error "an object of an incomplete class"
          | some c =>
            if c.bases > 0 || !c.vbases.isEmpty then .error "an object of a class with base classes"
            else if c.widths.any (·.isSome) then .error "an object of a class with bit-fields"
            else if c.isUnion then
              match al.cells[L.cellIndex al.ty path]? with
              | some (some (.int v)) =>
                let k := v.toNat
                match c.members[k]? with
                | some mt => pure ([(path ++ [k], mt, off + c.offsets.getD k 0)], false)
                | none => pure ([], false)
              | _ => pure ([], false)
            else pure ((c.members.zipIdx.map fun (mt, k) => (path ++ [k], mt, off + c.offsets.getD k 0)), false)
        | _ => pure ([], false)
      let rs ← kids.1.mapM fun (q, kt, ko) => overlapObjs t L al s e f q kt ko
      let outside := kids.2 || rs.any (·.2)
      pure ({ path := path, off := off, size := sz, ty := ty, partly := outside } :: (rs.map (·.1)).flatten, outside)

/-- S69's `exactObjs` (`11e3b14`), for `exactObjs_plain`. -/
def exactObjs (t : Target) (L : Layouts) (s e : Nat) (same : Ty → Bool) :
    Nat → List Nat → Ty → Nat → Except String (List (List Nat))
  | 0, _, _, _ => .error "objects nested too deeply"
  | f + 1, path, ty, off =>
    let sz := (L.sizeAlign t ty).1
    if !(off ≤ s && e ≤ off + sz) then .ok [] else do
      let me := if off == s && sz == e - s && same ty then [path] else []
      let kids : List (List Nat × Ty × Nat) ← match ty with
        | .array _ et n =>
          let es := (L.sizeAlign t et).1
          if es == 0 then pure [] else
          let i := (s - off) / es
          pure (if i < n then [(path ++ [i], et, off + i * es)] else [])
        | .classT id =>
          match L.cls? id with
          | none => .error "an object of an incomplete class"
          | some c =>
            if c.bases > 0 || !c.vbases.isEmpty then .error "an object of a class with base classes"
            else if c.widths.any (·.isSome) then .error "an object of a class with bit-fields"
            else pure (c.members.zipIdx.map fun (mt, k) => (path ++ [k], mt, off + c.offsets.getD k 0))
        | _ => pure []
      let rs ← kids.mapM fun (q, kt, ko) => exactObjs t L s e same f q kt ko
      pure (me ++ rs.flatten)

/-- S69's `regionWanted` on its allocation (`11e3b14`, the monadic prefix aside): a base class subobject `false` (S62's stop). -/
def regionWantedAt (L : Layouts) (al : Alloc) (p : Ptr) (ty : Ty) (arr : Bool) : Bool :=
  if !al.live || al.noObj || al.reuses.isSome || al.reusedBy.isSome || al.const then false else
  match placePath p arr with
  | none => true
  | some path =>
    let path := L.canon al.ty path
    if baseLast L al path then false else
    let here := L.typeAt al.ty path
    let same := if arr then Elab.unqualElem here == Elab.unqualElem ty else here == ty
    if !same then true
    else if path == [] then false
    else al.reused.any (·.isPrefixOf path.dropLast)

end S69

/-- A type whose classes, to depth `f`, have no base classes, no virtual base classes and no bit-fields: the types S69's walks
handled. -/
def plainTy (L : Layouts) : Nat → Ty → Prop
  | 0, _ => True
  | f + 1, .array _ e _ => plainTy L f e
  | f + 1, .classT id => match L.cls? id with
    | some c => c.bases = 0 ∧ c.vbases = [] ∧ (∀ w ∈ c.widths, w = none) ∧ ∀ m ∈ c.members, plainTy L f m
    | none => True
  | _ + 1, _ => True

theorem mapM_congr' {α β : Type} (F G : α → Except String β) :
    ∀ (l : List α), (∀ x ∈ l, F x = G x) → l.mapM F = l.mapM G
  | [], _ => rfl
  | x :: l, h => by
    simp only [List.mapM_cons]
    rw [h x (by simp), mapM_congr' F G l (fun y hy => h y (by simp [hy]))]

theorem mapM_map' {α β γ : Type} (F : β → Except String γ) (g : α → β) :
    ∀ (l : List α), (l.map g).mapM F = l.mapM (F ∘ g)
  | [] => rfl
  | x :: l => by simp only [List.map_cons, List.mapM_cons, mapM_map' F g l, Function.comp]

theorem mapM_mem {α β : Type} (F : α → Except String β) :
    ∀ (l : List α) (rs : List β), l.mapM F = .ok rs → ∀ r ∈ rs, ∃ x ∈ l, F x = .ok r
  | [], rs, h, r, hr => by
    simp only [List.mapM_nil] at h
    cases h; simp at hr
  | x :: l, rs, h, r, hr => by
    simp only [List.mapM_cons] at h
    cases hx : F x with
    | error err => simp [hx] at h; cases h
    | ok b =>
      cases hl : l.mapM F with
      | error err => simp [hx, hl] at h; cases h
      | ok bs =>
        simp [hx, hl] at h
        cases h
        simp only [List.mem_cons] at hr
        rcases hr with rfl | hr
        · exact ⟨x, by simp, hx⟩
        · obtain ⟨y, hy, hy'⟩ := mapM_mem F l bs hl r hr
          exact ⟨y, by simp [hy], hy'⟩

/-- `Part.obj`'s tag on S69's kids. -/
def tagObj (k : List Nat × Ty × Nat) : List Nat × Ty × Nat × Part := (k.1, k.2.1, k.2.2, .obj)

theorem widths_none (c : ClassLayout) (h : ∀ w ∈ c.widths, w = none) (k : Nat) : c.widths[k]?.getD none = none := by
  cases hk : c.widths[k]? with
  | none => rfl
  | some w => simpa using h w (List.mem_of_getElem? hk)

theorem filterMap_eq_map_of {α β : Type} (F : α → Option β) (G : α → β) :
    ∀ (l : List α), (∀ x ∈ l, F x = some (G x)) → l.filterMap F = l.map G
  | [], _ => rfl
  | x :: l, h => by
    simp only [List.filterMap_cons, h x (by simp), List.map_cons]
    rw [filterMap_eq_map_of F G l (fun y hy => h y (by simp [hy]))]

theorem classKids_plain (c : ClassLayout) (path : List Nat) (off : Nat) (hb : c.bases = 0) (hv : c.vbases = [])
    (hw : ∀ w ∈ c.widths, w = none) :
    classKids c false path off = (c.members.zipIdx.map fun (mt, k) => (path ++ [k], mt, off + c.offsets.getD k 0)).map tagObj := by
  unfold classKids
  simp only [hv, List.zipIdx_nil, List.map_nil, Bool.false_eq_true, ite_false, List.append_nil, List.map_map]
  apply filterMap_eq_map_of
  intro x _
  obtain ⟨mt, k⟩ := x
  simp [ClassLayout.isVirtualSlot, hb, List.getD_eq_getElem?_getD, widths_none c hw k, tagObj]

theorem partSize_obj (t : Target) (L : Layouts) (ty : Ty) : partSize t L .obj ty = (L.sizeAlign t ty).1 := rfl

/-- A bit-field of width `w` from bit `sh` of its first byte occupies `(sh + w + 7) / 8` bytes in part: those its bits are in. -/
theorem partSize_bits (t : Target) (L : Layouts) (sh w : Nat) (ty : Ty) : partSize t L (.bits sh w) ty = (sh + w + 7) / 8 := rfl

/-- An empty base class subobject has zero size ([intro.object]/8, Itanium's empty base). -/
theorem partSize_empty_base (t : Target) (L : Layouts) (id : Lookup.ClassId) (c : ClassLayout) (hc : L.cls? id = some c)
    (he : c.empty = true) : partSize t L .base (.classT id) = 0 := by
  simp [partSize, hc, he]

theorem overlapObjs_plain (t : Target) (L : Layouts) (al : Alloc) (s e : Nat) :
    ∀ (f : Nat) (path : List Nat) (ty : Ty) (off : Nat), plainTy L f ty →
      overlapObjs t L al s e f path ty off .obj = S69.overlapObjs t L al s e f path ty off
  | 0, _, _, _, _ => rfl
  | f + 1, path, ty, off, hp => by
    have hob : (Part.obj == Part.base) = false := rfl
    by_cases h1 : endedAlong al path = true
    · simp [overlapObjs, S69.overlapObjs, h1]
    by_cases ha : off + (L.sizeAlign t ty).1 ≤ s
    · simp [overlapObjs, S69.overlapObjs, h1, partSize_obj, hob, ha]
    by_cases hb : e ≤ off
    · simp [overlapObjs, S69.overlapObjs, h1, partSize_obj, hob, hb]
    simp only [overlapObjs, S69.overlapObjs, h1, partSize_obj, hob, Bool.false_and, Bool.false_eq_true, ite_false, ha, hb,
      decide_false, Bool.or_false]
    cases ty with
    | array c et n =>
      simp only [plainTy] at hp
      by_cases h3 : ((L.sizeAlign t et).1 == 0) = true
      · simp only [h3, ite_true, pure_bind, List.mapM_nil]
      simp only [h3, Bool.false_eq_true, ite_false, pure_bind]
      rw [mapM_map', mapM_map', mapM_congr' _ _ _ (fun i _ => by
        show overlapObjs t L al s e f (path ++ [i]) et (off + i * (L.sizeAlign t et).1) .obj =
          S69.overlapObjs t L al s e f (path ++ [i]) et (off + i * (L.sizeAlign t et).1)
        exact overlapObjs_plain t L al s e f _ et _ hp)]
      rfl
    | classT id =>
      simp only [plainTy] at hp
      cases hc : L.cls? id with
      | none => simp only [hc]; rfl
      | some c =>
        simp only [hc] at hp ⊢
        obtain ⟨hb, hv, hw, hm⟩ := hp
        have hb' : (decide (c.bases > 0) || !c.vbases.isEmpty) = false := by simp [hb, hv]
        have hw' : c.widths.any (·.isSome) = false := by
          simp only [List.any_eq_false]; intro x hx; simp [hw x hx]
        simp only [hb', hw', Bool.false_eq_true, ite_false]
        by_cases hu : c.isUnion = true
        · simp only [hu, ite_true]
          cases hcell : al.cells[L.cellIndex al.ty path]? with
          | none => simp
          | some o =>
            cases o with
            | none => simp
            | some v =>
              cases v with
              | int v =>
                cases hk : c.members[v.toNat]? with
                | none => simp [hk]
                | some mt =>
                  have hmt : plainTy L f mt := hm mt (List.mem_of_getElem? hk)
                  simp only [hk, unionKid, List.getD_eq_getElem?_getD, widths_none c hw, pure_bind, List.mapM_cons, List.mapM_nil]
                  rw [overlapObjs_plain t L al s e f _ mt _ hmt]
              | _ => simp
        · simp only [hu, Bool.false_eq_true, ite_false, pure_bind]
          rw [classKids_plain c path off hb hv hw, mapM_map']
          rw [mapM_congr' _ (fun (x : List Nat × Ty × Nat) => S69.overlapObjs t L al s e f x.1 x.2.1 x.2.2) _ (fun x hx => by
            obtain ⟨q, kt, ko⟩ := x
            simp only [Function.comp, tagObj]
            apply overlapObjs_plain
            simp only [List.mem_map] at hx
            obtain ⟨⟨mt, k⟩, hmem, heq⟩ := hx
            simp only [Prod.mk.injEq] at heq
            rw [← heq.2.1]
            exact hm mt (List.fst_mem_of_mem_zipIdx hmem))]
    | _ => rfl

theorem exactObjs_plain (t : Target) (L : Layouts) (s e : Nat) (same : Ty → Bool) :
    ∀ (f : Nat) (path : List Nat) (ty : Ty) (off : Nat), plainTy L f ty →
      exactObjs t L s e same f path ty off .obj = S69.exactObjs t L s e same f path ty off
  | 0, _, _, _, _ => rfl
  | f + 1, path, ty, off, hp => by
    by_cases h1 : (decide (off ≤ s) && decide (e ≤ off + (L.sizeAlign t ty).1)) = true
    · unfold exactObjs S69.exactObjs
      rw [partSize_obj]
      simp only [h1, Bool.not_true, Bool.false_eq_true, ite_false, show (Part.obj == Part.obj) = true from rfl, Bool.true_and]
      cases ty with
      | array c et n =>
        simp only [plainTy] at hp
        simp only [exactKids]
        by_cases h3 : ((L.sizeAlign t et).1 == 0) = true
        · simp only [h3, ite_true, pure_bind, List.mapM_nil]
        simp only [h3, Bool.false_eq_true, ite_false, pure_bind]
        by_cases h4 : (s - off) / (L.sizeAlign t et).1 < n
        · simp only [h4, ite_true, List.mapM_cons, List.mapM_nil]
          rw [exactObjs_plain t L s e same f _ et _ hp]
        · simp only [h4, ite_false, List.mapM_nil]
      | classT id =>
        simp only [plainTy] at hp
        simp only [exactKids]
        cases hc : L.cls? id with
        | none => simp only [hc]; rfl
        | some c =>
          simp only [hc] at hp ⊢
          obtain ⟨hb, hv, hw, hm⟩ := hp
          have hb' : (decide (c.bases > 0) || !c.vbases.isEmpty) = false := by simp [hb, hv]
          have hw' : c.widths.any (·.isSome) = false := by
            simp only [List.any_eq_false]; intro x hx; simp [hw x hx]
          simp only [hb', hw', Bool.false_eq_true, ite_false, pure_bind, show (Part.obj == Part.base) = false from rfl]
          rw [classKids_plain c path off hb hv hw, mapM_map']
          rw [mapM_congr' _ (fun (x : List Nat × Ty × Nat) => S69.exactObjs t L s e same f x.1 x.2.1 x.2.2) _ (fun x hx => by
            obtain ⟨q, kt, ko⟩ := x
            simp only [Function.comp, tagObj]
            apply exactObjs_plain
            simp only [List.mem_map] at hx
            obtain ⟨⟨mt, k⟩, hmem, heq⟩ := hx
            simp only [Prod.mk.injEq] at heq
            rw [← heq.2.1]
            exact hm mt (List.fst_mem_of_mem_zipIdx hmem))]
      | _ => rfl
    · have h1' : (decide (off ≤ s) && decide (e ≤ off + (L.sizeAlign t ty).1)) = false := by simpa using h1
      unfold exactObjs S69.exactObjs
      rw [partSize_obj]
      simp only [h1', Bool.not_false, ite_true]

/-- The kids `classKids` gives are one step below the object. -/
theorem classKids_paths (c : ClassLayout) (nv : Bool) (path : List Nat) (off : Nat) :
    ∀ x ∈ classKids c nv path off, ∃ k, x.1 = path ++ [k] := by
  intro x hx
  unfold classKids at hx
  simp only [List.mem_append, List.mem_filterMap, List.mem_map] at hx
  rcases hx with ⟨⟨mt, k⟩, _, hk⟩ | hx
  · refine ⟨k, ?_⟩
    split at hk
    · cases hk
    · split at hk
      · cases hk; rfl
      · split at hk <;> cases hk <;> rfl
  · split at hx
    · simp at hx
    · simp only [List.mem_map] at hx
      obtain ⟨⟨v, j⟩, _, rfl⟩ := hx
      exact ⟨_, rfl⟩

/-- The kids `exactKids` gives are one step below the object. -/
theorem exactKids_paths (t : Target) (L : Layouts) (s : Nat) (path : List Nat) (ty : Ty) (off : Nat) (part : Part)
    (ks : List (List Nat × Ty × Nat × Part)) (h : exactKids t L s path ty off part = .ok ks) :
    ∀ x ∈ ks, ∃ k, x.1 = path ++ [k] := by
  intro x hx
  unfold exactKids at h
  cases ty with
  | array c et n =>
    simp only at h
    split at h
    · cases h; simp at hx
    · simp only [pure, Except.pure, Except.ok.injEq] at h
      subst h
      split at hx
      · simp only [List.mem_singleton] at hx; subst hx; exact ⟨_, rfl⟩
      · simp at hx
  | classT id =>
    simp only at h
    split at h
    · cases h
    · simp only [pure, Except.pure, Except.ok.injEq] at h
      subst h
      exact classKids_paths _ _ path off x hx
  | _ => simp only [pure, Except.pure, Except.ok.injEq] at h; subst h; simp at hx

/-- Every path the exact walk gives extends the walk's own, and is the walk's own only where the walk reached a complete object, a
member or an element (`Part.obj`): never at a base class subobject or a bit-field (no object created in a base class subobject's
storage is that subobject, [intro.object]/2, /7; a bit-field has no address, [class.bit]/3). -/
theorem exactObjs_extends (t : Target) (L : Layouts) (s e : Nat) (same : Ty → Bool) :
    ∀ (f : Nat) (path : List Nat) (ty : Ty) (off : Nat) (part : Part) (qs : List (List Nat)),
      exactObjs t L s e same f path ty off part = .ok qs → ∀ q ∈ qs, path <+: q ∧ (q = path → part = .obj)
  | 0, _, _, _, _, qs, h => by simp [exactObjs] at h
  | f + 1, path, ty, off, part, qs, h => by
    unfold exactObjs at h
    by_cases hc : (!(decide (off ≤ s) && decide (e ≤ off + partSize t L part ty))) = true
    · rw [if_pos hc] at h
      cases h; intro q hq; simp at hq
    rw [if_neg hc] at h
    cases hk : exactKids t L s path ty off part with
    | error err => simp [hk, bind, Except.bind] at h
    | ok ks =>
      cases hm : ks.mapM (fun x => exactObjs t L s e same f x.1 x.2.1 x.2.2.1 x.2.2.2) with
      | error err => simp [hk, hm, bind, Except.bind] at h
      | ok rs =>
        simp only [hk, hm, bind, Except.bind, pure, Except.pure, Except.ok.injEq] at h
        subst h
        intro q hq
        simp only [List.mem_append] at hq
        rcases hq with hq | hq
        · split at hq
          · rename_i hme
            simp only [List.mem_singleton] at hq
            subst hq
            refine ⟨List.prefix_refl _, fun _ => ?_⟩
            simp only [Bool.and_eq_true, beq_iff_eq] at hme
            exact hme.1.1.1
          · simp at hq
        · simp only [List.mem_flatten] at hq
          obtain ⟨r, hr, hqr⟩ := hq
          obtain ⟨x, hx, hxr⟩ := mapM_mem _ ks rs hm r hr
          obtain ⟨k, hk'⟩ := exactKids_paths t L s path ty off part ks hk x hx
          have := (exactObjs_extends t L s e same f x.1 x.2.1 x.2.2.1 x.2.2.2 r hxr q hqr).1
          rw [hk'] at this
          refine ⟨List.IsPrefix.trans (List.prefix_append path [k]) this, fun heq => ?_⟩
          have hl := this.length_le
          rw [heq] at hl
          simp at hl
          omega

/-- The exact walk at a base class subobject never gives that subobject's path. -/
theorem exactObjs_base (t : Target) (L : Layouts) (s e : Nat) (same : Ty → Bool) (f : Nat) (path : List Nat) (ty : Ty)
    (off : Nat) (qs : List (List Nat)) (h : exactObjs t L s e same f path ty off .base = .ok qs) : path ∉ qs := by
  intro hq
  have := (exactObjs_extends t L s e same f path ty off .base qs h path hq).2 rfl
  cases this

/-- Off base class subobjects, `regionWanted`'s decision is S69's. -/
theorem regionWantedAt_old (L : Layouts) (al : Alloc) (p : Ptr) (ty : Ty) (arr : Bool)
    (h : ∀ path, placePath p arr = some path → baseLast L al (L.canon al.ty path) = false) :
    regionWantedAt L al p ty arr = S69.regionWantedAt L al p ty arr := by
  unfold regionWantedAt S69.regionWantedAt
  split
  · rfl
  · cases hp : placePath p arr with
    | none => rfl
    | some path => simp only [h path hp, Bool.false_eq_true, ite_false]

/-- At a base class subobject of a live allocation that is not const and no part of S68's reuse chains, a placement new-expression
creates its object in a region of the derived object's storage (S74; S69's `regionWanted` was false there, S62's stop). -/
theorem regionWantedAt_base (L : Layouts) (al : Alloc) (p : Ptr) (ty : Ty) (arr : Bool) (path : List Nat)
    (hl : (!al.live || al.noObj || al.reuses.isSome || al.reusedBy.isSome || al.const) = false)
    (hp : placePath p arr = some path) (hb : baseLast L al (L.canon al.ty path) = true) :
    regionWantedAt L al p ty arr = true := by
  unfold regionWantedAt
  simp only [hl, Bool.false_eq_true, ite_false, hp, hb, ite_true]

/-- `viewDecay` at an allocation that is no non-allocating call's region gives it back and changes nothing. -/
theorem viewDecay_noView (a : Nat) (T : Ty) (st : State) (al : Alloc) (hg : st.allocs[a]? = some al)
    (hv : al.viewOf = none) : viewDecay a T st = .ok (.inr a) st := by
  simp only [viewDecay, getAlloc, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get, hg, pure, EStateM.pure, hv]

/-- A decay at the start of an allocation that is no non-allocating call's region is S73's (`decayStartAt`, S73's `decayStart` body
after its stop for such a region, which it no longer has). -/
theorem decayStart_noView (a0 a : Nat) (ty : Ty) (st : State) (al : Alloc) (hc : curAlloc a0 st = .ok a st)
    (hg : st.allocs[a]? = some al) (hv : al.viewOf = none) :
    decayStart a0 ty st = decayStartAt a0 a (unqual ty) st := by
  simp only [decayStart, bind, EStateM.bind, hc, getAlloc, get, getThe, MonadStateOf.get, EStateM.get, hg, pure, EStateM.pure,
    hv, Option.isSome_none, Bool.false_eq_true, ite_false]
