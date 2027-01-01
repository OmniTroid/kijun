import Cxx.Eval.Const
import Formal.PadZero
import Formal.CreatedPad
/-! The padding of folded forms (S85; [dcl.constexpr]/4, [basic.indet]/1, [basic.start.static]/2, [dcl.init.general]/5;
MODEL.md 9.1's and 9.2's S85 [D]s), and the bytes of records of the dynamic type (S85's bug fix). The cheap properties:

- `recordLeaves_nil`, `recordLeaves_nondyn`, `regionLeaves_nondyn`: without an object of a class with a record of the dynamic type
  of its own, no record leaf, so the bytes a walk computes are as before S85's fix.
- `unmarkAll`, `unmarkAll_fold`, `unmarkAll_maybeZero`: without the padding steps, the two folded forms are one list, so the
  padding step is the only difference S85 makes to a folded form (and `markZero_unmark` still holds for `PadStep.zero`).
- `foldObject_fold_last`, `foldLast_fold`, `foldObject_none`: with the constant mode's padding states the folded form's last step
  is its padding step, which the machine's `.build` finds (`foldLast`); without them it is S83's form (`foldObject_marked`).
- `foldLast_nil`, `foldLast_other`: a list whose last step is no fold's padding step is evaluated as before S85.
- `setFoldPads_nil`, `setFoldPads_cons`, `padMark_fold_one`: a fold's padding step writes its ranges, by their offsets from the
  object; a single range gives each of its bytes its state (`padAt_latest`).
- `resultPad_static`, `resultPad_auto`, `resultPad_temp`, `padAt_result`: the result object of `constEvalObj` begins with the
  padding state of the storage the folded initialization runs in.
- `foldedPads_unknown`, `foldedPads_unchanged`, `foldedPads_cover`, `coalescePads_start`, `foldedPads_only`: the boundary gives no ranges where the
  machine does not know the padding, none where the initialization changed nothing, and a range with its state for every byte it
  changed and only for those. -/
namespace Cxx.Eval

theorem recordLeaves_nil (L : Layouts) : recordLeaves L [] = [] := rfl

theorem recordLeaves_nondyn (L : Layouts) (os : List RegionObj)
    (h : ∀ o ∈ os, ∀ id, o.ty = .classT id → ((L.cls? id).map (·.vptr)).getD false = false) : recordLeaves L os = [] := by
  unfold recordLeaves
  rw [List.filterMap_eq_nil_iff]
  intro o ho
  split
  · rename_i id hty
    simp [h o ho id hty]
  · rfl

theorem regionLeaves_nondyn (L : Layouts) (objs : List (Alloc × List RegionObj))
    (h : ∀ p ∈ objs, ∀ o ∈ p.2, ∀ id, o.ty = .classT id → ((L.cls? id).map (·.vptr)).getD false = false) :
    regionLeaves L objs = objs.flatMap fun (al, os) =>
      (os.filter fun o => match o.ty with | .classT _ | .array .. => false | _ => true).map (regionLeaves.leafOf L al) := by
  unfold regionLeaves
  have : (objs.flatMap fun (_, os) => recordLeaves L os) = [] := by
    rw [List.flatMap_eq_nil_iff]
    intro p hp
    exact recordLeaves_nondyn L p.2 (h p hp)
  rw [this, List.append_nil]
  congr 1

end Cxx.Eval

namespace Cxx.Elab

/-- The list of initializations without any padding step (`TExpr.padding`). -/
def unmarkAll (inits : List (List Nat × TExpr)) : List (List Nat × TExpr) :=
  inits.filter fun (_, e) => match e with
    | .padding _ => false
    | _ => true

theorem unmarkAll_fold (body : List (List Nat × TExpr)) (rs : List (Nat × Nat × Repr.Pad)) :
    unmarkAll (body ++ [([], .padding (.fold rs))]) = unmarkAll body := by
  simp [unmarkAll, List.filter_append]

theorem unmarkAll_maybeZero (body : List (List Nat × TExpr)) :
    unmarkAll (([], .padding .maybeZero) :: body) = unmarkAll body := by
  simp [unmarkAll]

/-- With the constant mode's padding states, the folded form is a `build` whose last step is its padding step. -/
theorem foldObject_fold_last (env : Env) (c : Lookup.ClassId) (vals : List (List Nat × CVal))
    (rs : List (Nat × Nat × Repr.Pad)) (x : TExpr) (h : env.foldObject c vals (some rs) = .ok x) :
    ∃ body, x = .build (.classT c) (body ++ [([], .padding (.fold rs))]) := by
  simp only [Env.foldObject, bind, Except.bind] at h
  split at h
  · simp at h
  · rename_i lits _
    simp only [pure, Except.pure, Except.ok.injEq] at h
    exact ⟨lits ++ env.foldRecords c vals, by rw [← h, List.append_assoc]⟩

/-- The two folded forms have the same steps but their padding step. -/
theorem foldObject_same_steps (env : Env) (c : Lookup.ClassId) (vals : List (List Nat × CVal))
    (rs : List (Nat × Nat × Repr.Pad)) (x y : TExpr) (hx : env.foldObject c vals (some rs) = .ok x)
    (hy : env.foldObject c vals none = .ok y) :
    ∃ body, x = .build (.classT c) (body ++ [([], .padding (.fold rs))]) ∧
      y = .build (.classT c) (([], .padding .maybeZero) :: body) := by
  simp only [Env.foldObject, bind, Except.bind] at hx hy
  split at hx
  · simp at hx
  · rename_i lits hl
    rw [hl] at hy
    simp only [pure, Except.pure, Except.ok.injEq] at hx hy
    exact ⟨lits ++ env.foldRecords c vals, by rw [← hx, List.append_assoc], hy.symm⟩

/-- Without them it is S83's form (`Formal/PadZero.lean`'s `foldObject_marked`, `Formal/ConstCtor.lean`'s `foldObject_build`,
`Formal/ConstDyn.lean`'s `foldObject_nondyn`, whose `env.foldObject c vals` is this one). -/
theorem foldObject_none (env : Env) (c : Lookup.ClassId) (vals : List (List Nat × CVal)) :
    env.foldObject c vals none = env.foldObject c vals := rfl

end Cxx.Elab

namespace Cxx.Eval

theorem foldLast_fold (body : List (List Nat × TExpr)) (rs : List (Nat × Nat × Repr.Pad)) :
    foldLast (body ++ [([], .padding (.fold rs))]) = some (body, rs) := by
  simp [foldLast]

theorem foldLast_nil : foldLast [] = none := rfl

/-- A list whose last step is no fold's padding step is evaluated as before S85 (`evalInto`'s `.build`, `none`). -/
theorem foldLast_other (body : List (List Nat × TExpr)) (q : List Nat) (e : TExpr)
    (h : ∀ rs, (q, e) ≠ ([], .padding (.fold rs))) : foldLast (body ++ [(q, e)]) = none := by
  unfold foldLast
  simp only [List.getLast?_concat]
  split
  · rename_i rs hq
    exact absurd (by simpa using hq) (h rs)
  · rfl

theorem setFoldPads_nil (i lo hi : Nat) (s : State) : (setFoldPads i lo hi []).run s = .ok () s := rfl

theorem setFoldPads_cons (i lo hi l h : Nat) (p : Repr.Pad) (rs : List (Nat × Nat × Repr.Pad)) :
    setFoldPads i lo hi ((l, h, p) :: rs) = (do setPads i (lo + l) (min hi (lo + h)) p; setFoldPads i lo hi rs) := rfl

/-- A fold's padding step of one range within the object sets that range's bytes, by their offsets from the object, to its
state. -/
theorem setFoldPads_one (i lo hi l h : Nat) (p : Repr.Pad) (s : State) (al : Alloc) (hs : s.allocs[i]? = some al)
    (hlt : lo + l < min hi (lo + h)) :
    (setFoldPads i lo hi [(l, h, p)]).run s =
      .ok () { s with allocs := s.allocs.set! i { al with pads := (lo + l, min hi (lo + h), p) :: al.pads } } := by
  rw [setFoldPads_cons]
  have := setPads_spec i (lo + l) (min hi (lo + h)) p s al hs hlt
  simp only [EStateM.run] at this ⊢
  simp only [bind, EStateM.bind, this]
  rfl

/-- And so each byte of the range reads that state, where the machine knows the storage (`padKnown`). -/
theorem padMark_fold_one (al : Alloc) (lo hi l h x : Nat) (p : Repr.Pad) (hk : padKnown al = true) (h1 : lo + l ≤ x)
    (h2 : x < min hi (lo + h)) : padAt { al with pads := (lo + l, min hi (lo + h), p) :: al.pads } x = p :=
  padAt_latest al (lo + l) (min hi (lo + h)) x p hk h1 h2

theorem resultPad_static (v : Lookup.VarId) : resultPad (some (.var v, true)) = .zero := rfl
theorem resultPad_auto (v : Lookup.VarId) : resultPad (some (.var v, false)) = .err := rfl
theorem resultPad_temp (t : Lookup.TempId) (g : Bool) : resultPad (some (.temp t, g)) = .opaque := rfl
theorem resultPad_none : resultPad none = .opaque := rfl

/-- The result object's storage, just made with the padding state `resultPad` gives, reads that state at every byte
(`Formal/CreatedPad.lean`'s `padAt_fresh` for the opaque case). -/
theorem padAt_result (al : Alloc) (obj : Option (Obj × Bool)) (x : Nat) (hk : padKnown al = true) (h : al.pads = []) :
    padAt { al with pad := resultPad obj } x = resultPad obj := by
  have hk' : padKnown { al with pad := resultPad obj } = true := by simpa [padKnown] using hk
  unfold padAt
  split
  · rename_i hn; simp [hk'] at hn
  · simp [h]

theorem foldedPads_unknown (al : Alloc) (lo hi : Nat) (h : padKnown al = false) : foldedPads al lo hi = none := by
  simp [foldedPads, h]

/-- An initialization that changed no byte's padding state gives no range: the folded form leaves every byte as it is. -/
theorem foldedPads_unchanged (al : Alloc) (lo hi : Nat) (hk : padKnown al = true) (hs : hi - lo ≤ 65536) (h : al.pads = []) :
    foldedPads al lo hi = some [] := by
  have : ¬ (65536 < hi - lo) := by omega
  simp [foldedPads, hk, this, h]
  rw [List.filterMap_eq_nil_iff.mpr (fun _ _ => rfl)]
  rfl

/-- Every byte of the subobject whose padding state the initialization changed is covered by a range with its state. -/
theorem foldedPads_cover (al : Alloc) (lo hi : Nat) (rs : List (Nat × Nat × Repr.Pad)) (h : foldedPads al lo hi = some rs)
    (k : Nat) (hk : k < hi - lo) (hc : al.pads.any (fun (l, h, _) => l ≤ lo + k && lo + k < h) = true) :
    ∃ r ∈ rs, r.1 ≤ k ∧ k < r.2.1 ∧ r.2.2 = padAt al (lo + k) := by
  unfold foldedPads at h
  split at h
  · cases h
  · simp only [Option.some.injEq] at h
    subst h
    apply coalescePads_cover
    simp only [List.mem_filterMap, List.mem_range]
    exact ⟨k, hk, by simp [hc]⟩

/-- Each range `coalescePads` gives starts at a byte it is given, with that byte's state. -/
theorem coalescePads_start (per : List (Nat × Repr.Pad)) : ∀ r ∈ coalescePads per, (r.1, r.2.2) ∈ per := by
  induction per with
  | nil => intro r h; simp [coalescePads] at h
  | cons hd rest ih =>
    obtain ⟨x0, p0⟩ := hd
    intro r hr
    unfold coalescePads at hr
    cases hc : coalescePads rest with
    | nil =>
      rw [hc] at hr
      simp only [List.mem_singleton] at hr
      subst hr; simp
    | cons q more =>
      obtain ⟨lo, hi, q0⟩ := q
      rw [hc] at hr
      simp only at hr
      split at hr
      · simp only [List.mem_cons] at hr
        rcases hr with hr | hr
        · subst hr; simp
        · exact List.mem_cons_of_mem _ (ih r (by rw [hc]; exact List.mem_cons_of_mem _ hr))
      · simp only [List.mem_cons] at hr
        rcases hr with hr | hr
        · subst hr; simp
        · exact List.mem_cons_of_mem _ (ih r (by rw [hc]; exact List.mem_cons.mpr hr))

/-- A range the boundary gives starts at a byte the initialization changed, with that byte's state (`padAt`). -/
theorem foldedPads_only (al : Alloc) (lo hi : Nat) (rs : List (Nat × Nat × Repr.Pad)) (h : foldedPads al lo hi = some rs) :
    ∀ r ∈ rs, r.1 < hi - lo ∧ al.pads.any (fun (l, h, _) => l ≤ lo + r.1 && lo + r.1 < h) = true ∧
      r.2.2 = padAt al (lo + r.1) := by
  unfold foldedPads at h
  split at h
  · cases h
  · simp only [Option.some.injEq] at h
    subst h
    intro r hr
    have hm := coalescePads_start _ r hr
    simp only [List.mem_filterMap, List.mem_range] at hm
    obtain ⟨k, hk, he⟩ := hm
    split at he
    · rename_i hc
      simp only [Option.some.injEq, Prod.mk.injEq] at he
      obtain ⟨h1, h2⟩ := he
      subst h1
      exact ⟨hk, hc, h2.symm⟩
    · cases he

end Cxx.Eval
