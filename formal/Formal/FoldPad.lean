import Cxx.Eval.Const
import Formal.PadZero
import Formal.CreatedPad
/-! The padding of folded forms (S85; [dcl.constexpr]/4, [basic.indet]/1, [basic.start.static]/2, [dcl.init.general]/5;
MODEL.md 9.1's and 9.2's S85 [D]s), and the bytes of records of the dynamic type (S85's bug fix). The cheap properties:

- `recordLeaves_nil`, `recordLeaves_nondyn`, `regionLeaves_nondyn`: without an object of a class with a record of the dynamic type
  of its own, no record leaf, so the bytes a walk computes are as before S85's fix. -/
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
