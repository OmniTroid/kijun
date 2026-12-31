import Cxx.Eval.Const
import Cxx.Syntax.Parser
import Cxx.Sema.Sequencing
/-! Explicit calls of the replaceable global allocation and deallocation functions by their operator-function-ids, and storage
that holds no object (S67; [over.call.func], [basic.stc.dynamic], [new.delete.single], [new.delete.array], [intro.object]/13,
/14, /16, [expr.const.core]/2; MODEL.md 3, 9.1, 9.2, 9.4 and 14). The cheap properties:

- `allocFnId_plain`, `allocFnId_array`: the parser's id-expression of an operator-function-id `operator new` or `operator new[]`
  (`Expr.allocFn`, at the parser's point).
- `implicitAllocParams_new`, `implicitAllocParams_delete`, `implicitAllocParams_no_align`: without <new>, the candidates are the
  implicit declarations whose parameter types a program can name, none with a parameter of type `std::align_val_t`.
- `seq_allocCall`, `kids_allocCall`: the new node is sequenced as a call is ([expr.call]/8) and its operands are its arguments;
  every other node's sequencing and operands are as before (the sequencing step and `TExpr.kids` gained one case each, the
  node's own), so no tree of a program without such a call changes.
- `whyNot_allocCall`: constant evaluation finds an invocation of a function that is not constexpr ([expr.const.core]/2), a
  rule, so a constant expression that calls one of these functions is not one, and ill-formed where one is required (S70:
  restated for every form but the non-allocating ones, whose rule is the invocation's, `whyNot_nonAlloc`).
- `allocStorage_spec`: an allocation function call's storage is a new allocation, live, holding no object (`Alloc.noObj`),
  of the size and family requested, and the state is the old one with it appended.
- `liveAlloc_noObj`: an access to storage that holds no object stops as not in the reference yet, never undefined (implicit
  object creation's choice, MODEL.md 9.4's S67 [I]).
- `deallocCall_null`: `operator delete(nullptr)` and the others change no state ([basic.stc.dynamic.deallocation]/4).
- `deallocCall_size`: a sized deallocation function called for storage an allocation function call returned with another
  size argument is undefined ([new.delete.single]/11, [new.delete.array]/10).
- `firstObj_spec`, `firstObj_large`: a placement new-expression whose placement argument points to the start of storage that
  holds no object and that the new object fits gives that allocation the allocated type, its cells the type's (`placeFirst`):
  it then holds an object, still live, of the same storage; one that does not fit stops. -/
namespace Cxx

namespace Parse
open Cxx.Lex (Token Tok)

theorem allocFnId_plain (st : Lookup.State) (k : String) (ts : List Token) (h : ¬ (∃ a b r, ts = a :: b :: r ∧
    a.tok = .punct "[" ∧ b.tok = .punct "]")) :
    allocFnId st k ts = (.allocFn s!"operator {k}" st.len, ts) := by
  unfold allocFnId
  split
  · rename_i a b r
    exact absurd ⟨_, _, r, rfl, rfl, rfl⟩ h
  · rfl

theorem allocFnId_array (st : Lookup.State) (k : String) (l l' : Nat) (o o' : PP.Origin) (rest : List Token) :
    allocFnId st k ({ tok := .punct "[", line := l, origin := o } :: { tok := .punct "]", line := l', origin := o' } :: rest) =
      (.allocFn s!"operator {k}[]" st.len, rest) := by
  simp [allocFnId]

end Parse

namespace Elab

theorem implicitAllocParams_new : implicitAllocParams "operator new" = [[.basic .ulong]] := by
  simp [implicitAllocParams]

theorem implicitAllocParams_delete :
    implicitAllocParams "operator delete" = [[.ptr false (.basic .void)], [.ptr false (.basic .void), .basic .ulong]] := by
  simp [implicitAllocParams]

theorem implicitAllocParams_no_align (n : String) (ps : List Ty) (h : ps ∈ implicitAllocParams n) (e : Lookup.EnumId) :
    .enumT e ∉ ps := by
  unfold implicitAllocParams at h
  split at h
  · simp at h; subst h; simp
  · split at h
    · simp at h; rcases h with rfl | rfl <;> simp
    · simp at h

theorem kids_allocCall (nw ar : Bool) (ps : List Ty) (f : Option Lookup.FunId) (args : List TExpr) (s : Seq) :
    (TExpr.allocCall nw ar ps f args s).kids = args := by
  simp [TExpr.kids]

theorem whyNot_allocCall (t : Target) (L : Layouts) (consts : Consts) (nu : Lookup.VarId → Bool)
    (cw : Lookup.FunId → Bool → NotConstant) (fuel : Nat) (nw ar : Bool) (ps : List Ty) (f : Option Lookup.FunId)
    (args : List TExpr) (s : Seq)
    (hp : ps ≠ [.basic .ulong, .ptr false (.basic .void)]) :
    whyNot t L consts nu cw (fuel + 1) (.allocCall nw ar ps f args s) = .call := by
  simp only [whyNot]
  split
  all_goals first
    | (simp_all; done)
    | (cases nw <;> cases ar <;> simp_all <;> (rename_i hx; exact hx _ _ _ _ rfl rfl rfl rfl))

/-- S70: the non-allocating forms are constexpr ([new.syn]): the invocation's rule (`Env.callWhy`). -/
theorem whyNot_nonAlloc (t : Target) (L : Layouts) (consts : Consts) (nu : Lookup.VarId → Bool)
    (cw : Lookup.FunId → Bool → NotConstant) (fuel : Nat) (ar : Bool) (f : Lookup.FunId) (args : List TExpr) (s : Seq) :
    whyNot t L consts nu cw (fuel + 1) (.allocCall true ar [.basic .ulong, .ptr false (.basic .void)] (some f) args s) =
      cw f false := by
  simp [whyNot]

/-- `.call` is a rule ([expr.const.core]/2's invocation of a non-constexpr function), not the machine's case. -/
theorem allocCall_not_machine : NotConstant.machine .call = false := rfl

end Elab

namespace Sequencing

theorem seq_allocCall (o : Seq) (fuel : Nat) (nw ar : Bool) (ps : List Ty) (f : Option Lookup.FunId) (args : List TExpr)
    (s : Seq) :
    expr o (fuel + 1) (.allocCall nw ar ps f args s) = .allocCall nw ar ps f (args.map (expr o fuel)) (fix o s) := by
  simp [expr]

end Sequencing

namespace Eval

theorem allocStorage_spec (n : Nat) (arr : Bool) (al : Option Nat) (s : State) :
    (allocStorage n arr al).run s =
      .ok s.allocs.size { s with allocs := s.allocs.push { ty := .basic .void, live := true, cells := #[], call := some (n, arr),
                                                           noObj := true, align := al, pad := .indet } } := by
  simp [allocStorage, get, getThe, MonadStateOf.get, EStateM.get, set, MonadStateOf.set, EStateM.set, bind, EStateM.bind,
    pure, EStateM.pure, EStateM.run]

theorem allocStorage_noObj (n : Nat) (arr : Bool) (al : Option Nat) (s s' : State) (i : Nat)
    (h : (allocStorage n arr al).run s = .ok i s') :
    ∃ a, s'.allocs[i]? = some a ∧ a.noObj = true ∧ a.live = true ∧ a.call = some (n, arr) ∧ a.cells = #[] := by
  rw [allocStorage_spec] at h
  cases h
  exact ⟨{ ty := .basic .void, live := true, cells := #[], call := some (n, arr), noObj := true, align := al, pad := .indet }, by simp, rfl,
    rfl, rfl, rfl⟩

theorem liveAlloc_noObj (i : Nat) (s : State) (a : Alloc) (h : s.allocs[i]? = some a) (hl : a.live = true)
    (hn : a.noObj = true) : ∃ m, (liveAlloc i).run s = .error (.notYet m) s := by
  simp [liveAlloc, getAlloc, noObjStop, stop, h, hl, hn, bind, EStateM.bind, get, getThe, MonadStateOf.get, EStateM.get,
    throw, throwThe, MonadExceptOf.throw, EStateM.throw, EStateM.run, pure, EStateM.pure]

theorem deallocCall_null (prog : Program) (arr : Bool) (size align : Option Nat) (nt : Bool) (s : State) :
    (deallocCall prog arr .null size align nt).run s = .ok () s := by
  have h : (Ptr.null == Ptr.null) = true := rfl
  simp [deallocCall, h, pure, EStateM.pure, EStateM.run]

theorem deallocCall_size (prog : Program) (arr : Bool) (a n sz : Nat) (nt : Bool) (s : State) (al : Alloc)
    (h : s.allocs[a]? = some al) (hl : al.live = true) (hc : al.call = some (n, arr)) (hn : al.noObj = true)
    (ha : al.align = none) (hs : sz ≠ n) (hr : al.reusedBy = none) (hg : al.region = none) (hv : al.viewOf = none) :
    ∃ m, (deallocCall prog arr (.whole a [] false) (some sz) none nt).run s = .error (.undefined m) s := by
  have hp : (Ptr.whole a [] false == Ptr.null) = false := rfl
  simp [deallocCall, canonStart, regionBase, hg, hr, hv, hp, getAlloc, allocOf, h, hl, hc, hn, ha, hs, ub, stop, bind, EStateM.bind, get, getThe,
    MonadStateOf.get, EStateM.get, pure, EStateM.pure, throw, throwThe, MonadExceptOf.throw, EStateM.throw, EStateM.run]

theorem firstObj_spec (L : Layouts) (t : Target) (al : Alloc) (n : Nat) (ty : Ty) (hs : (L.sizeAlign t ty).1 ≤ n)
    (hal : (L.sizeAlign t ty).2 ≤ al.storageAlign) :
    ∃ al', firstObj L t al n ty = .ok al' ∧ al'.ty = ty ∧ al'.noObj = false ∧ al'.live = al.live ∧ al'.call = al.call ∧
      al'.cells.size = L.cellCount ty := by
  have hnot1 : ¬ (n < (L.sizeAlign t ty).1) := Nat.not_lt.mpr hs
  have hnot2 : ¬ (al.storageAlign < (L.sizeAlign t ty).2) := Nat.not_lt.mpr hal
  simp [firstObj, hnot1, hnot2, noCells]

/-- The first object created in storage an allocation function call returned does not fit: a stop (`placeNope`), never an
allocation of the allocated type. -/
theorem firstObj_large (L : Layouts) (t : Target) (al : Alloc) (n : Nat) (ty : Ty) (hs : n < (L.sizeAlign t ty).1) :
    ∃ m, firstObj L t al n ty = .error m := by
  simp [firstObj, hs]

end Eval

end Cxx
