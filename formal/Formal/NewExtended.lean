import Cxx.Eval.Const
import Cxx.Sema.Sequencing
/-! New-expressions and delete-expressions of types with new-extended alignment (S78; [basic.align]/3, [expr.new]/20, /29,
[expr.delete]/8 to /10, [class.dtor]/15, [new.delete.single]/11, [new.delete.array]/10; MODEL.md 3, 9.1 and 14). The cheap
properties:

- `selectAlloc_resolve`, `selectAllocNew_old`: for a type without new-extended alignment whose first argument list (the size,
  then the new-placement's arguments) matches a function, /20's two resolutions select what S77's `Env.selectAlloc` selected,
  and the alignment argument is not in the list, so every earlier new-expression elaborates as before;
  `selectAllocNew_first`: for a type with new-extended alignment the first argument list is the size, the alignment, then the
  placement arguments; `selectAllocNew_second`: where it matches nothing, the list without the alignment argument;
  `selectAllocNew_added`: for a type without new-extended alignment whose first list matches nothing, the second has the
  alignment argument immediately after the size.
- `alignArg_old`, `alignArg_ext`: the alignment argument is passed exactly for a new-extended alignment.
- `usualDeallocWith_shape`: the function `Env.usualDeallocWith` selects, if <new> declares it, is a global deallocation
  function whose first parameter is `void*`, with a parameter of type `std::align_val_t` exactly when an alignment argument is
  passed (/9's preference: only functions with one remain when the type has new-extended alignment) and one of type
  `std::size_t` exactly when the sized form is selected; `usualDeallocWith_align`: it is passed that alignment.
- `usualDealloc_old`, `usualDeallocArray_old`: for a type without new-extended alignment they are S77's selections, by
  parameter-type-list (`Formal/NewDelete.lean`'s `usualDealloc_params`, `Formal/NewArray.lean`'s `usualDeallocArray_params`),
  with no alignment argument; `usualDealloc_ext`: for new-extended alignment `operator delete(void*, std::size_t,
  std::align_val_t)` in some order of its last two parameters, passed the type's alignment.
- `deallocAlignWhy_old`: for a deallocation function without an alignment parameter the machine's precondition check is S65's
  (`Alloc.deletable`); `deallocAlignWhy_same`: one passed the alignment argument the storage was allocated with meets it. -/

namespace Cxx.Elab

theorem selectAlloc_resolve (env : Env) (cands : List FunSig) (as : List R) (sig : FunSig)
    (h : env.selectAlloc cands as = .ok sig) : env.allocResolve cands as = .ok (some sig) := by
  unfold Env.selectAlloc at h
  cases hr : env.allocResolve cands as with
  | error e => rw [hr] at h; cases h
  | ok o =>
    rw [hr] at h
    cases o with
    | none => simp [bind, Except.bind, err] at h
    | some s => simp [bind, Except.bind, pure, Except.pure] at h; rw [h]

theorem selectAllocNew_old (env : Env) (cands : List FunSig) (size : R) (al : Option R) (rs : List R) (sig : FunSig)
    (h : env.selectAlloc cands (size :: rs) = .ok sig) :
    env.selectAllocNew cands size al false rs = .ok (sig, false) := by
  have hr := selectAlloc_resolve env cands (size :: rs) sig h
  unfold Env.selectAllocNew
  simp [hr, bind, Except.bind, pure, Except.pure]

theorem selectAllocNew_first (env : Env) (cands : List FunSig) (size a : R) (rs : List R) (sig : FunSig)
    (h : env.allocResolve cands (size :: a :: rs) = .ok (some sig)) :
    env.selectAllocNew cands size (some a) true rs = .ok (sig, true) := by
  unfold Env.selectAllocNew
  simp [h, bind, Except.bind, pure, Except.pure]

theorem selectAllocNew_second (env : Env) (cands : List FunSig) (size a : R) (rs : List R) (sig : FunSig)
    (h1 : env.allocResolve cands (size :: a :: rs) = .ok none) (h2 : env.allocResolve cands (size :: rs) = .ok (some sig)) :
    env.selectAllocNew cands size (some a) true rs = .ok (sig, false) := by
  unfold Env.selectAllocNew
  simp [h1, h2, bind, Except.bind, pure, Except.pure]

theorem selectAllocNew_added (env : Env) (cands : List FunSig) (size a : R) (rs : List R) (sig : FunSig)
    (h1 : env.allocResolve cands (size :: rs) = .ok none) (h2 : env.allocResolve cands (size :: a :: rs) = .ok (some sig)) :
    env.selectAllocNew cands size (some a) false rs = .ok (sig, true) := by
  unfold Env.selectAllocNew
  simp [h1, h2, bind, Except.bind, pure, Except.pure]

theorem alignArg_old (a : Nat) (h : newExtended a = false) : alignArg a = none := by
  simp [alignArg, h]

theorem alignArg_ext (a : Nat) (h : newExtended a = true) : alignArg a = some a := by
  simp [alignArg, h]

theorem usualDeallocWith_align (env : Env) (p : Nat) (n : String) (al : Option Nat) (sized : Bool) :
    (env.usualDeallocWith p n al sized).align = al := rfl

theorem usualDeallocWith_shape (env : Env) (p : Nat) (n : String) (al : Option Nat) (sized : Bool) (f : Lookup.FunId)
    (h : (env.usualDeallocWith p n al sized).fn = some f) :
    ∃ sig ∈ env.globalFns p n, sig.fn = f ∧ ∃ rest, sig.params = .ptr false (.basic .void) :: rest ∧
      hasAlignParam rest = al.isSome ∧ rest.any (· == .basic .ulong) = sized ∧
      rest.length = (if al.isSome then 1 else 0) + (if sized then 1 else 0) := by
  simp only [Env.usualDeallocWith, Option.map_eq_some_iff] at h
  obtain ⟨sig, hs, rfl⟩ := h
  have hm := List.mem_of_find?_eq_some hs
  have hp := List.find?_some hs
  refine ⟨sig, hm, rfl, ?_⟩
  revert hp
  cases hq : sig.params with
  | nil => simp
  | cons t rest =>
    intro hp
    cases t with
    | ptr c t' =>
      cases c with
      | true => simp at hp
      | false =>
        cases t' with
        | basic b =>
          cases b <;> simp at hp
          refine ⟨rest, rfl, ?_⟩
          exact ⟨hp.1.1, hp.1.2, hp.2⟩
        | _ => simp at hp
    | _ => simp at hp

theorem usualDeallocWith_none (env : Env) (p : Nat) (n : String) (sized : Bool) (f : Lookup.FunId)
    (h : (env.usualDeallocWith p n none sized).fn = some f) :
    ∃ sig ∈ env.globalFns p n, sig.fn = f ∧
      sig.params = (if sized then [.ptr false (.basic .void), .basic .ulong] else [.ptr false (.basic .void)]) := by
  obtain ⟨sig, hm, hf, rest, hq, _, hu, hl⟩ := usualDeallocWith_shape env p _ _ _ f h
  refine ⟨sig, hm, hf, ?_⟩
  rw [hq]
  cases sized with
  | false =>
    simp at hl
    simp [hl]
  | true =>
    match rest, hu, hl with
    | [x], hu, _ => simp at hu; simp [hu]

theorem usualDealloc_old (env : Env) (p : Nat) (t : Ty) (f : Lookup.FunId) (hn : newExtended (env.alignOfTy t) = false)
    (h : (env.usualDealloc p t).fn = some f) :
    ∃ sig ∈ env.globalFns p "operator delete", sig.fn = f ∧ sig.params = [.ptr false (.basic .void), .basic .ulong] := by
  unfold Env.usualDealloc at h
  rw [alignArg_old _ hn] at h
  simpa using usualDeallocWith_none env p _ true f h

theorem usualDealloc_none (env : Env) (p : Nat) (t : Ty) (hn : newExtended (env.alignOfTy t) = false) :
    (env.usualDealloc p t).align = none := by
  simp [Env.usualDealloc, usualDeallocWith_align, alignArg_old _ hn]

theorem usualDealloc_ext (env : Env) (p : Nat) (t : Ty) (f : Lookup.FunId) (he : newExtended (env.alignOfTy t) = true)
    (h : (env.usualDealloc p t).fn = some f) :
    (env.usualDealloc p t).align = some (env.alignOfTy t) ∧
    ∃ sig ∈ env.globalFns p "operator delete", sig.fn = f ∧ ∃ rest, sig.params = .ptr false (.basic .void) :: rest ∧
      hasAlignParam rest = true ∧ rest.any (· == .basic .ulong) = true ∧ rest.length = 2 := by
  refine ⟨by simp [Env.usualDealloc, usualDeallocWith_align, alignArg_ext _ he], ?_⟩
  unfold Env.usualDealloc at h
  rw [alignArg_ext _ he] at h
  obtain ⟨sig, hm, hf, rest, hq, ha, hu, hl⟩ := usualDeallocWith_shape env p _ _ _ f h
  exact ⟨sig, hm, hf, rest, hq, by simpa using ha, hu, by simpa using hl⟩

theorem usualDeallocArray_old (env : Env) (p : Nat) (t : Ty) (f : Lookup.FunId) (hn : newExtended (env.alignOfTy t) = false)
    (h : (env.usualDeallocArray p t).fn = some f) :
    ∃ sig ∈ env.globalFns p "operator delete[]", sig.fn = f ∧
      (sig.params = [.ptr false (.basic .void)] ∨ sig.params = [.ptr false (.basic .void), .basic .ulong]) := by
  unfold Env.usualDeallocArray at h
  rw [alignArg_old _ hn] at h
  obtain ⟨sig, hm, hf, hq⟩ := usualDeallocWith_none env p _ _ f h
  refine ⟨sig, hm, hf, ?_⟩
  rw [hq]
  split <;> simp

end Cxx.Elab

namespace Cxx.Eval

theorem deallocAlignWhy_old (m s : String) (a : Alloc) :
    (deallocAlignWhy m s none a.align).isNone = a.deletable := by
  unfold deallocAlignWhy Alloc.deletable
  cases a.align <;> simp

theorem deallocAlignWhy_same (m s : String) (x : Nat) : deallocAlignWhy m s (some x) (some x) = none := by
  simp [deallocAlignWhy]

end Cxx.Eval
