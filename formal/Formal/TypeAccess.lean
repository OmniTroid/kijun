import Cxx.Eval.Const
/-! [basic.lval]/11 for scalar accesses (S70; [basic.fundamental]/2, /3, /6, /7, /9, [conv.qual]/2; MODEL.md 9.1's S70 entry). The
cheap properties:

- `typeAccess_self`, `accessValue_self`, `typeAccess_cv`: an access through a glvalue of the object's own type (or a type differing
  from it only in cv-qualification) is `.same`, and its value is unchanged, so every program without an access through another
  scalar type runs as before S70 (`checkAccess`'s scalar branch accepts `.same` and `.value`, `readAt` and `writeAt` apply
  `accessValue`, which is the identity there).
- `typeAccess_enum_int`, `typeAccess_int_enum`, `typeAccess_schar_int`, `typeAccess_long_llong`, `typeAccess_float_int`,
  `typeAccess_ptr_long`: the accesses [basic.lval]/11 makes undefined are `.bad`: an enumeration through its underlying type and
  back, an `int` through `signed char` (not in /11's third bullet), `long` through `long long`, `float` through `int`, an `int*`
  through `long`.
- `typeAccess_char_schar`: MODEL.md 9.1's S70 [I]: a `char` through `signed char` is `.bad` (no type corresponds to `char`).
- `typeAccess_uint_int`, `typeAccess_int_uint`, `typeAccess_char_uchar`, `typeAccess_uchar_int`, `typeAccess_char_int`: the
  corresponding unsigned and signed types and `unsigned char` on a narrow character type are `.value`; `char` and `unsigned char`
  on another type `.repr` (a stop).
- `correspondingB_bits`, `counterpart_inverse`: corresponding types have one width, and a value of the object's type read through
  the corresponding type and written back through it is the value it was ([basic.fundamental]/3), on the target `lp64`.

The non-allocating call (S70; [new.delete.placement]/2, [intro.object]/13, /14, /16; MODEL.md 9.1's S70 [D], 9.4's S70 [I]):

- `nonAllocCall_const`, `nonAllocCall_null`, `nonAllocCall_start`: in the constant mode the call's result is its argument and the
  state unchanged ([intro.object]/16 creates nothing there); the null pointer value gives itself; at the start of storage an
  allocation function call returned holding no object the result is that pointer and the state unchanged (S68's choice).
- `canonStart_view_done`: once implicit object creation chose the empty set in a call's region, the pointer to its start is the
  argument ("Returns: ptr").
- `commitView_spec`, `commitView_other`, `viewChoose_none`: committing to the empty set changes only the view's `viewOf`; an
  allocation that is no view is never touched. -/
namespace Cxx

namespace Eval

theorem typeAccess_self (t : Ty) : typeAccess t t = .same := by
  simp [typeAccess, Overload.similar]

theorem accessValue_self (tg : Target) (t : Ty) (v : Val) : accessValue tg t t v = v := by
  unfold accessValue
  split
  · rename_i f o x ho hf
    have : f = o := by rw [ho] at hf; cases hf; rfl
    subst this
    cases f <;> simp (config := { decide := true })
  · rfl

/-- Glvalue and object types that differ only in the cv-qualification of what pointers point to are similar. -/
theorem typeAccess_cv (t : Ty) : typeAccess (.ptr true t) (.ptr false t) = .same := by
  simp [typeAccess, Overload.similar, unqual]

theorem typeAccess_enum_int (e : Lookup.EnumId) : typeAccess (.basic .int) (.enumT e) = .bad := by
  simp [typeAccess, Overload.similar, Overload.decompose, unqual, accessChar]

theorem typeAccess_int_enum (e : Lookup.EnumId) : typeAccess (.enumT e) (.basic .int) = .bad := by
  simp [typeAccess, Overload.similar, Overload.decompose, unqual, accessChar]

theorem typeAccess_schar_int : typeAccess (.basic .schar) (.basic .int) = .bad := by decide

theorem typeAccess_char_schar : typeAccess (.basic .schar) (.basic .char) = .bad := by decide

theorem typeAccess_long_llong : typeAccess (.basic .llong) (.basic .long) = .bad := by decide

theorem typeAccess_float_int : typeAccess (.basic .int) (.basic .float) = .bad := by decide

theorem typeAccess_ptr_long : typeAccess (.basic .long) (.ptr false (.basic .int)) = .bad := by decide

theorem typeAccess_uint_int : typeAccess (.basic .uint) (.basic .int) = .value := by decide

theorem typeAccess_int_uint : typeAccess (.basic .int) (.basic .uint) = .value := by decide

theorem typeAccess_char_uchar : typeAccess (.basic .uchar) (.basic .char) = .value := by decide

theorem typeAccess_uchar_int : typeAccess (.basic .uchar) (.basic .int) = .repr := by decide

theorem typeAccess_char_int : typeAccess (.basic .char) (.basic .int) = .repr := by decide

theorem correspondingB_bits (tg : Target) (o r : Basic) (h : correspondingB o = some r) : r.bits tg = o.bits tg := by
  cases o <;> simp [correspondingB] at h <;> subst h <;> rfl

theorem emod_hmod (x m : Int) : x.emod m = x % m := rfl

theorem counterpart_inverse (o r : Basic) (x : Int) (h : correspondingB o = some r) :
    accessValue .lp64 (.basic r) (.basic o)
      (accessValue .lp64 (.basic o) (.basic r) (.int (convertInt .lp64 o x))) = .int (convertInt .lp64 o x) := by
  cases o <;> simp [correspondingB] at h <;> subst h <;>
    simp (config := { decide := true }) [accessValue, unqual, convertInt, Basic.bits, Basic.isSigned, Target.lp64, emod_hmod] <;>
    (repeat' split) <;> omega

theorem nonAllocCall_const (n : Nat) (p : Ptr) (arr : Bool) (s : State) (h : s.cmode.isSome = true) :
    (nonAllocCall n p arr).run s = .ok p s := by
  simp [nonAllocCall, inConst, h, get, getThe, MonadStateOf.get, EStateM.get, bind, EStateM.bind, pure, EStateM.pure,
    EStateM.run]

theorem nonAllocCall_null (n : Nat) (arr : Bool) (s : State) : (nonAllocCall n .null arr).run s = .ok .null s := by
  unfold nonAllocCall
  cases h : s.cmode <;>
  simp [inConst, h, canonStart, allocOf, get, getThe, MonadStateOf.get, EStateM.get, bind, EStateM.bind, pure,
    EStateM.pure, EStateM.run]

theorem ptr_whole_self (b : Nat) : (Ptr.whole b [] false == Ptr.whole b [] false) = true := by
  simp [BEq.beq, instBEqPtr.beq]

theorem nonAllocAt_start (n m : Nat) (b : Nat) (arr arr' : Bool) (s : State) (bl : Alloc)
    (h : s.allocs[b]? = some bl) (hl : bl.live = true) (hc : bl.call = some (m, arr')) (hn : bl.noObj = true) (hm : n ≤ m) :
    (nonAllocAt n (.whole b [] false) b arr).run s = .ok (.whole b [] false) s := by
  simp [nonAllocAt, getAlloc, h, hl, hc, hn, storageSize, hm, ptr_whole_self, get, getThe,
    MonadStateOf.get, EStateM.get, bind, EStateM.bind, pure, EStateM.pure, EStateM.run]

theorem nonAllocCall_start (n m : Nat) (b : Nat) (arr arr' : Bool) (s : State) (bl : Alloc) (hc0 : s.cmode = none)
    (h : s.allocs[b]? = some bl) (hl : bl.live = true) (hc : bl.call = some (m, arr')) (hn : bl.noObj = true)
    (hv : bl.viewOf = none) (hr : bl.reusedBy = none) (hm : n ≤ m) :
    (nonAllocCall n (.whole b [] false) arr).run s = .ok (.whole b [] false) s := by
  have hs := nonAllocAt_start n m b arr arr' s bl h hl hc hn hm
  simp only [EStateM.run] at hs
  unfold nonAllocCall
  simp [inConst, hc0, canonStart, getAlloc, h, hv, hr, allocOf, get, getThe, MonadStateOf.get, EStateM.get, bind,
    EStateM.bind, pure, EStateM.pure, EStateM.run, hs]

theorem canonStart_view_done (a : Nat) (q : Ptr) (s : State) (al : Alloc) (h : s.allocs[a]? = some al)
    (hv : al.viewOf = some (q, true)) : (canonStart (.whole a [] false)).run s = .ok q s := by
  simp [canonStart, getAlloc, h, hv, get, getThe, MonadStateOf.get, EStateM.get, bind, EStateM.bind, pure, EStateM.pure,
    EStateM.run]

theorem commitView_spec (a : Nat) (q : Ptr) (d : Bool) (s : State) (al : Alloc) (h : s.allocs[a]? = some al)
    (hv : al.viewOf = some (q, d)) :
    (commitView (.whole a [] false)).run s =
      .ok q { s with allocs := s.allocs.set! a { al with viewOf := some (q, true) } } := by
  simp [commitView, getAlloc, h, hv, get, getThe, MonadStateOf.get, EStateM.get, modify, modifyGet, MonadStateOf.modifyGet,
    EStateM.modifyGet, bind, EStateM.bind, pure, EStateM.pure, EStateM.run]

theorem commitView_other (p : Ptr) (s : State) (hp : ∀ a, p ≠ .whole a [] false) : (commitView p).run s = .ok p s := by
  unfold commitView
  split
  · rename_i a; exact absurd rfl (hp a)
  · rfl

theorem viewChoose_none (a : Nat) (ty : Ty) (arith : Bool) (s : State) (al : Alloc) (h : s.allocs[a]? = some al)
    (hv : al.viewOf = none) : (viewChoose a ty arith).run s = .ok none s := by
  simp [viewChoose, getAlloc, h, hv, get, getThe, MonadStateOf.get, EStateM.get, bind, EStateM.bind, pure, EStateM.pure,
    EStateM.run]

end Eval

end Cxx
