// Mirrors formal/Cxx/Eval/Machine.lean: the abstract machine in reference-execution mode.
// Every operation the draft makes undefined stops the execution with the rule it violates.
#include "lang.h"
#include "memptr.h"
#include "dyncast.h"
#include "except.h"
#include "repr.h"

namespace lang {
namespace {

// Pointer values, [basic.compound]/3. An object that is not an array element counts as an
// array of one.
enum class PK : u8 { Null, Elem, Whole };
struct Ptr {
  PK kind = PK::Null;
  u32 alloc = 0;
  u32 path[kMaxPath];
  u32 pathN = 0;
  u32 idx = 0, bound = 0;   // Elem: element idx (or one past the end) of the array at `path`
  bool past = false;        // Whole: one past the object at `path`
};
bool samePath(const Ptr& a, const Ptr& b) {
  if (a.alloc != b.alloc || a.pathN != b.pathN) return false;
  for (u32 i = 0; i < a.pathN; i++)
    if (a.path[i] != b.path[i]) return false;
  return true;
}
bool samePtr(const Ptr& a, const Ptr& b) {
  if (a.kind != b.kind) return false;
  if (a.kind == PK::Null) return true;
  if (!samePath(a, b)) return false;
  return a.kind == PK::Elem ? a.idx == b.idx && a.bound == b.bound : a.past == b.past;
}

// MemPtr: a pointer to data member value (Val.memPtr in Machine.lean; memptr::MemPtrV), held in
// `p`: null for the null member pointer value; otherwise `p.alloc` the class of the member, `p.path`
// its steps (`up`, `down`, then `member`), `p.idx` the number of steps of `up` and `p.bound` of
// `down`.
// Dyn: the record of the dynamic type of an object of a polymorphic class, in its first cell
// (ClassLayout::vptr): the class and the phase that the last step of a constructor or destructor
// recorded, in `p` the path to this subobject from an object of that class (its canonical path in a
// most derived object of the class), and in the machine's `dynPaths` from `objFrom`, `objN` steps, the
// path in the allocation of the object of that class whose constructor or destructor set it (Val.dyn in
// Machine.lean); a cell without a value records that the object is outside its lifetime and not under
// construction or destruction.
// S72 (Val.unset in Machine.lean): Unset, a prvalue of an unsigned ordinary character type whose value is indeterminate
// (`i` 1) or erroneous (`i` 0), produced only where semantic analysis marked the evaluation (TK::UCharValue, [basic.indet]/2).
// S92 (Val.fn in Machine.lean): Fn, a pointer to the function `fn`; the null pointer value of a pointer to function type is a
// Ptr's null, as the object pointers'.
enum class VK : u8 { Int, Ptr, Void, Obj, MemPtr, Dyn, Unset, Fn };
struct Val {
  VK kind = VK::Void;
  u64 i = 0;   // bits, sign- or zero-extended per the value's type
  Ptr p;
  // Obj: a prvalue of class type, its cells in the machine's `objCells` from `objFrom`
  u32 objFrom = 0, objN = 0;
  // S88 (Val.obj in Machine.lean): and, where `pads`, the padding states of the bytes of its outermost union subobjects, by offsets
  // from its first byte, in the machine's `objPads` from `padFrom` (unionPadsOf); without `pads` the producer has no source object
  u32 padFrom = 0, padN = 0;
  bool pads = false;
  lookup::ClassId dcls{};   // Dyn: the class and the phase
  DynPhase phase = DynPhase::Started;
  lookup::FunId fn{};       // Fn: the function
};

struct Loc {
  u32 alloc;
  u32 path[kMaxPath];
  u32 pathN;
};

struct Cell {
  bool init;   // false: an uninitialized (erroneous) value, [basic.indet]/1
  Val v;
  // S62 (Alloc.indet in Machine.lean): a cell of an object a placement new-expression created that no initialization has
  // written: an indeterminate value ([expr.new]/10, [basic.indet]/1; MODEL.md 9.1 [I]), whose reading is undefined
  bool indet = false;
  // S76 (Alloc.repr in Machine.lean): with `indet`, a cell of an object implicit object creation by a call of a non-allocating
  // form created over bytes whose values it does not know (with values, from which the created object's value would come by
  // one reading of [intro.object]/13, MODEL.md 9.1's S76 [I]); every write replaces the cell, ending the mark.
  bool repr = false;
  // S84 (Alloc.reprWide in Machine.lean): with `repr`, the bytes held the extra bits of a bit-field wider than its type after a
  // store to it (repr::Pad::WideStore) when implicit object creation created it, so that a read names the case (reprStop).
  bool reprWide = false;
};
struct Alloc {
  TypeId ty;
  bool live;
  u32 cellFrom, cellN;
  // The object map's construction states (Alloc.states in Machine.lean, MODEL.md 9.1): the first of
  // the entries of its subobjects whose state a step of semantic analysis set, in Machine::stateEntries
  // (NONE for none). Not a cell.
  u32 states = 0xffffffffu;
  // Its complete object is a const object whose initialization is complete ([basic.type.qualifier]/1,
  // [dcl.type.cv]/4; Alloc.const in Machine.lean): one semantic analysis recorded (Program::constObjs,
  // TK::ConstObj), set at the end of its initialization (markConst), or a string literal object.
  bool isConst = false;
  // S61 (Alloc.ended in Machine.lean): the first of the entries of its subobjects whose lifetime an explicit destructor call
  // or a pseudo-destructor call ended while the allocation lives on, in Machine::endedEntries (NONE for none).
  u32 ended = 0xffffffffu;
  // S62 (Alloc.vacant): the first of the entries, in Machine::endedEntries, of the places among `ended` where a placement
  // new-expression's initialization ended by an exception, which no object occupies (NONE for none).
  u32 vacant = 0xffffffffu;
  // S62 (Alloc.constNew): the complete object is a const object a placement new-expression created, of dynamic storage
  // duration ([expr.new]/10), not one of static or automatic storage duration ([basic.life]/12).
  bool constNew = false;
  // S63 (Alloc.dynamic): the storage a non-placement new-expression obtained from operator new(std::size_t), performed by the
  // machine: its object has dynamic storage duration, is never destroyed implicitly, and its storage ends when a
  // delete-expression deallocates it (`live` false); never reused.
  bool dynamic = false;
  // S64 (Alloc.arrayNew): the storage an array new-expression that is not an array placement new-expression obtained from
  // operator new[](std::size_t): its object is the array object, which an array delete expression deletes.
  bool arrayNew = false;
  // S75 (Alloc.cookie): for an array new-expression's storage, the array allocation overhead the policy puts before its array
  // object (arrayCookie of its element type when it was allocated); 0 otherwise.
  u64 cookie = 0;
  // S77: the alignment the alignment-specifiers of the variable whose storage this is give it (Program::alignObjs), 0 for
  // none: storageBaseAlign aligns its start to the larger of it and its type's (Alloc.declAlign in Machine.lean).
  u64 declAlign = 0;
  // S65 (Alloc.align): the storage an allocation function with an alignment parameter returned, with the alignment value.
  bool aligned = false;
  u64 align = 0;
  // S67 (Alloc.call): the storage a call of a replaceable allocation function by its operator-function-id returned, with the
  // size argument `callN`, `callArr` for operator new[]; S67 (Alloc.noObj): it holds no object (`ty` void, no cells);
  // S67 (Alloc.callFreed): a deallocation function called by its operator-function-id deallocated it.
  bool call = false, callArr = false, noObj = false, callFreed = false;
  u64 callN = 0;
  // S68 (Alloc.implicit in Machine.lean): its objects are the array implicit object creation chose at the first operation
  // whose definedness depended on them (implicitChoose); (Alloc.reusedBy, Alloc.reuses): the allocation whose objects reused
  // this one's storage after the lifetime of the object a placement new-expression created there ended, and the one whose
  // storage this one's reused (NONE for none).
  bool implicit = false;
  u32 reusedBy = 0xffffffffu, reuses = 0xffffffffu;
  // S69 (Alloc.region, .regions, .reused, .partly in Machine.lean): the storage root whose storage, at `regionOff`, this
  // allocation's object occupies (NONE for none); of a storage root, the first of its region allocations in
  // Machine::regionLinks; the first of the entries, in Machine::endedEntries, of the places among `ended` a reuse ended, and of
  // those among them whose storage was only partly reused.
  u32 region = 0xffffffffu;
  u64 regionOff = 0;
  u32 regions = 0xffffffffu;
  u32 reused = 0xffffffffu, partly = 0xffffffffu;
  // S67 (Alloc.storageAlign): the alignment of the storage of an allocation function call: the default new alignment
  // (DESIGN.md component 1, 16), or the alignment argument if larger.
  // S70 (Alloc.viewOf in Machine.lean): the allocation a call of a non-allocating form returns a pointer to the start of,
  // standing for the region of its size at its pointer argument `viewPtr`; `viewDone` once implicit object creation chose the
  // empty set there. Cleared (with `view`) once it chose objects, the allocation then a region allocation holding them.
  bool view = false, viewDone = false;
  Ptr viewPtr = Ptr();
  // S71 (Alloc.unbegun, .arith, .placedFirst, .around, .aroundOf in Machine.lean): the first of the entries, in
  // Machine::endedEntries, of the places among `ended` whose lifetime implicit object creation did not begin (subobjects not of
  // implicit-lifetime types, [intro.object]/13's note); pointer arithmetic or a pointer other than the start used the implicitly
  // created array; its first element is the object a placement new-expression created; the array allocation the object of class
  // type at the start of an allocation function call's storage is the first element of, and its inverse (NONE for none).
  u32 unbegun = 0xffffffffu;
  bool arith = false, placedFirst = false;
  u32 around = 0xffffffffu, aroundOf = 0xffffffffu;
  // S73 (Alloc.need in Machine.lean): of the array implicit object creation created, how many of its elements the operations so far
  // needed through the pointers at its own level (markNeed).
  u64 need = 0;
  // S81 (Alloc.pad, Alloc.pads in Machine.lean): the state of the padding bits of its storage when it was obtained (zero for
  // static storage duration, erroneous for automatic, indeterminate for dynamic; Opaque for every other allocation), and the
  // first of the ranges of its storage whose padding state changed since, in Machine::padEntries, the latest first (NONE).
  repr::Pad pad = repr::Pad::Opaque;
  u32 pads = 0xffffffffu;
  u64 storageAlign() const { return aligned && align > 16 ? align : 16; }
};
// A subobject's construction state, by its canonical path (in Machine::statePaths), and the next
// entry of its allocation.
// S69: a link of a storage root's list of region allocations (Alloc::regions).
struct RegionLink {
  u32 alloc, next;
};
// S81: a range [lo, hi) of an allocation's storage whose padding state became `p` (Alloc::pads), and the next entry.
struct PadEntry {
  u64 lo, hi;
  repr::Pad p;
  u32 next;
};
// S88 (Val.obj's second field in Machine.lean): a range of padding states a class value carries, by offsets from its first byte.
struct ObjPad {
  u64 lo, hi;
  repr::Pad p;
};
struct StateEntry {
  u32 next;
  u32 pathFrom, pathN;
  CState st;
};

enum class Flow : u8 { Normal, Break, Continue, Return };

// ConstQuery.ofProgram in Elab.lean (S58, MODEL.md 9.2's S58 [D]): the query of the machine's constant mode at termination
// ([basic.start.term]/3), answered from the program's tables, which Sema::termTables wrote at the end of translation: the
// program as executed (its definitions, its parameters' points of destruction the sequencing step's), Env.constCallWhy by
// the table (Unknown for an index outside it, which names no function), Env.notUsable by the table (true outside it), and
// what constant evaluation knows of each object at the end.
struct ProgQuery : ConstQuery {
  const Program& p;
  explicit ProgQuery(const Program& x) : p(x) {
    depth = x.constexprDepth;
    steps = x.constexprSteps;
  }
  NotConst callWhy(lookup::FunId f) const override { return f.v < p.endCallWhy.n ? p.endCallWhy[f.v] : NotConst::Unknown; }
  const TFun* def(lookup::FunId f) const override { return p.def(f); }
  bool notUsable(lookup::VarId v) const override { return v.v < p.endNotUsable.n ? p.endNotUsable[v.v] != 0 : true; }
  bool paramAtEnd(TypeId) const override { return false; }
  bool sequenced() const override { return true; }
  lookup::FunId typeInfoEq() const override { return p.endTypeInfoEq; }
  bool typeInfoClass(lookup::ClassId& out) const override {
    if (p.endTypeInfoCls.v == NONE) return false;
    out = p.endTypeInfoCls;
    return true;
  }
  bool badCastDefined() const override { return p.endBadCast; }
  bool badArrayNewLengthDefined() const override { return p.endBadArrayNewLength; }
  bool outside(const Obj& o, TypeId& ty, bool& usable, Vec<Scalar>& vals, Vec<u32>& paths, bool& ok,
               const char*& why) const override {
    for (u32 i = 0; i < p.endObjs.n; i++) {
      const Program::EndObj& e = p.endObjs[i];
      if (!(e.obj.var == o.var && e.obj.temp == o.temp)) continue;
      ty = e.ty;
      usable = e.usable;
      ok = e.ok;
      if (e.why) why = e.why;
      for (u32 k = 0; k < e.valsN; k++) {
        const Program::EndScalar& x = p.endScalars[e.valsFrom + k];
        vals.push(Scalar{paths.n, x.pathN, x.c});
        for (u32 j = 0; j < x.pathN; j++) paths.push(p.endPaths[x.pathFrom + j]);
      }
      return true;
    }
    return false;
  }
};

// S65's message for a new-expression's exception path whose deallocation function has no alignment parameter on storage an
// allocation function with one returned (excPathMissing in Machine.lean).
const char* const kExcPathMissing =
    "the deallocation function of the new-expression's exception path, which has no alignment parameter ([expr.new]/29, [expr.delete]/9), called for storage an allocation function with an alignment parameter returned";
// S78 (deallocAlignWhy): [new.delete.single]/11's and [new.delete.array]/10's alignment precondition for a deallocation function
// passed the alignment argument `passed` (0: no alignment parameter) on the storage `a`: nullptr where it holds, else the
// message (`missing` for a function without one on storage with one), written to `buf` (400 bytes) where formatted.
const char* deallocAlignWhy(char* buf, const char* missing, const char* subject, u64 passed, const Alloc& a) {
  if (passed == 0) return a.aligned ? missing : nullptr;
  if (!a.aligned)
    snprintf(buf, 400, "%s is passed the alignment argument %llu ([expr.delete]/9, /10: the type has new-extended alignment), for storage an allocation function without an alignment parameter returned",
             subject, static_cast<unsigned long long>(passed));
  else if (a.align != passed)
    snprintf(buf, 400, "%s is passed the alignment argument %llu ([expr.delete]/10: the alignment of the type of the deleted object), not the alignment argument %llu passed to the allocation function that returned the storage",
             subject, static_cast<unsigned long long>(passed), static_cast<unsigned long long>(a.align));
  else
    return nullptr;
  return buf;
}
struct Machine;
void stopWhyOf(const Machine& m, ConstResult& out);

struct Machine {
  const Target& t;
  const Program& prog;
  Types& types;

  Vec<Alloc> allocs;
  Vec<Cell> cells;
  // For each cell: its width if it is a bit-field (else 0), and the cell, of its allocation,
  // standing for its memory location ([intro.memory]/3); Layouts.cellBits in Types.lean.
  Vec<u32> cellW, cellLoc;
  // The allocation of an object the typed tree names (Obj in lang.h): the objects of the variables
  // with static storage duration and of the temporaries bound to references with static storage
  // duration, one each for the program; and those of the frames, of parameters, variables with
  // automatic storage duration and temporaries bound to references there, a new one for each
  // execution of a declaration in each call ([basic.stc.auto]/1), the latest found first.
  // Mirrors State.globals and Frame.locals in Machine.lean.
  struct Bind { Obj obj; u32 alloc; };
  Vec<Bind> globals;
  // Per global (TGlobal::block): 0 not initialized, 1 its initialization under way, 2 initialized, 3 its
  // destruction begun (State.staticBusy, staticDone, staticGone in Machine.lean); and the objects with
  // static storage duration by the indices of their globals, in the order of their deemed construction
  // (State.constructed, oldest first here), with whether their destruction has begun.
  Vec<u8> staticPhase;
  Vec<u32> constructed;
  bool terminating = false;
  // State.constPhase in Machine.lean: the constant initializations at the program's start, whose values are constant
  // expressions' ([expr.const.core]/9: every object whose lifetime did not begin within the evaluation is within its
  // lifetime throughout it), so the checks of construction states and records of the dynamic type are not made (S46).
  bool constPhase = false;
  // The machine's constant mode (S52; State.cmode in Machine.lean, DESIGN.md component 7): an evaluation as a core
  // constant expression at a point of semantic analysis (constEvalCall), each bullet of [expr.const.core]/2 a check at
  // the step that meets it; what it knows of the program there is the query's. None in reference execution.
  const ConstQuery* cq = nullptr;
  // State.cexprs: the full-expressions evaluated ([implimits]); the rule a check of the constant mode met, with its
  // message (Stop.notConst).
  u32 cexprs = 0;
  NotConst cwhy = NotConst::Unknown;
  char cmsg[600] = {0};
  // State.outside: the objects whose lifetime did not begin within the evaluation that it names (variables, and
  // temporaries references extend), each an allocation made the first time ([expr.const.core]/9), and whether it is
  // usable in constant expressions.
  // `named` (S56): an id-expression of the evaluation named it (OutsideObj.named).
  struct Outside { Obj o; u32 alloc; bool usable; bool isStatic; bool named = false; };
  Vec<Outside> outside;
  // State.cunspec (S56): the unspecified object of the referenced type each reference not usable in constant expressions,
  // whose lifetime did not begin within the evaluation, is treated as binding to ([expr.const.core]/9).
  struct Unspec { Obj o; u32 alloc; };
  Vec<Unspec> cunspec;
  // State.cresult (S55): the result object of the class prvalue constEvalObj evaluates, when it is a variable's or a
  // temporary's whose initialization this is: the object, its storage duration, and the allocation made for it.
  bool cres = false;
  Obj cresObj;
  bool cresStatic = false;
  u32 cresAlloc = 0;
  // State.cstrs (S53): the string literal objects of the evaluation, the TK::StrLit expression whose units each holds,
  // and whether a pointer value from outside the evaluation designates it (one per conversion) or an evaluation of the
  // string-literal within the evaluation created it (one per evaluation; constStr).
  struct ConstStr { u32 alloc; u32 e; bool outside; u32 ev = NONE; };   // ev: S54's identity (ConstStr.ev)
  Vec<ConstStr> cstrs;
  // State.ctemps, State.cextends (S53): the allocations of the temporaries created within the evaluation (TK::Temp)
  // and of those a reference extends (TK::Extend), for the boundary.
  Vec<u32> ctemps, cextends;
  // State.ctinfos (S56): the constant mode's type_info objects, one per type, each an allocation made the first time.
  struct CTypeInfo { TypeId ty; u32 alloc; };
  Vec<CTypeInfo> ctinfos;
  Vec<Bind> locals;      // the current frame starts at frameBase
  u32 frameBase = 0;
  u64 steps = 0;
  u64 stepLimit = 50000000;
  u32 depth = 0;
  const u32 depthLimit = 200000;

  bool stopped = false;
  char stopMsg[600];
  // An exception in flight ([except.throw]; Stop.thrown and Unwind in Machine.lean): the allocation of
  // its exception object, the guard that receives it (NONE for the program, where no handler was found),
  // the call depth from which the objects of the frames are destroyed on its way, and the situation in
  // which the guard invokes std::terminate instead of a handler getting control (nullptr for none).
  struct Exc {
    bool active = false;
    u32 alloc = 0, guard = NONE, depth = 0;
    const char* term = nullptr;
  };
  Exc exc;
  // What ends the search for a handler ([except.handle]; Guard in Machine.lean), oldest first, each
  // identified by its index: a try block whose compound-statement control is in (TS::Try, its statement);
  // the body of a function with a non-throwing exception specification at a call depth, and whether its own
  // objects are destroyed before std::terminate (/7); the initialization of a non-block variable
  // ([basic.start.dynamic]/8); the initialization of a handler's variable, at a call depth
  // ([except.throw]/9).
  enum class GK : u8 { Try, Nothrow, Init, Mechanism };
  struct Guard {
    GK kind;
    u32 stmt, depth;
    bool own;
  };
  Vec<Guard> guards;
  // The exception objects of the active handlers, the most recently activated last: that one is the
  // currently handled exception ([except.handle]/9, /10; State.caught).
  Vec<u32> caughtObjs;
  // The depth of calls (Ctx.depth): 0 at the program's start, one more in each function called.
  u32 callDepth = 0;
  // In the initialization of a handler's variable: the exception object and how the handler matched it
  // (TK::Caught, TK::CaughtValue; Ctx.caught).
  bool inCaught = false;
  u32 caughtAlloc = 0;
  except::Conv caughtConv;
  // For each initialization of an object by a list in progress, from its mark in `known` on: its
  // subobjects known to be initialized whose initialization completed (TK::Done), the last completed last,
  // with their types and whether each is destroyed as a complete object ([except.ctor]/3; State.known).
  struct Known {
    Loc l;
    TypeId ty;
    bool complete;
  };
  Vec<Known> known;
  Vec<u32> knownMarks;
  // String literal objects created so far, and the bytes the program wrote.
  // `e` (S58): the TK::StrLit expression that created it, for the constant mode's copy at termination (termTarget).
  struct StrObj { Basic b; u32 from, n, alloc, e; };
  Vec<StrObj> strings;
  Vec<char> output;
  // While jumping to a label of a switch: the case value sought, or the default.
  bool seeking = false, seekDefault = false;
  u64 seekVal = 0;
  // Scalars read and written by the evaluations in progress, as (allocation, cell) keys,
  // for [intro.execution]/10.
  Vec<u64> reads, writes;
  Vec<u32> temps;   // temporaries of the full-expressions being evaluated, innermost last
  // The temporaries a reference extends whose declaration's initialization is under way (TK::Extend), oldest first,
  // which that declaration owns ([class.temporary]/6, /11); those of each variable with static storage duration, by
  // its index among the globals, for the order of their destruction ([basic.start.term]/4).
  Vec<u32> extended;
  struct Owned { u32 gi, alloc; };
  Vec<Owned> extendedBy;
  // State.staticTemps in Machine.lean (S57): the allocation of each temporary with static storage duration a reference
  // extends, by its object, for [basic.start.term]/3 (Program.constDestruction).
  struct StaticTemp { Obj obj; u32 alloc; };
  Vec<StaticTemp> staticTemps;
  // The temporaries a reference member of an object that is not a variable extends, by the object's allocation,
  // oldest first (State.ownedBy in Machine.lean, S45): a parameter whose lifetime ends when its function exits and
  // an exception object, each destroyed just after its owner ([class.temporary]/6, /11). A parameter destroyed at the
  // end of the full-expression has its temporaries just before it among the full-expression's (`temps`).
  struct OwnedBy { u32 owner, alloc; };
  Vec<OwnedBy> ownedBy;
  // State.paramPos in Machine.lean (S46): for each parameter whose lifetime ends when its function exits, the number of
  // the temporaries (`temps`) when its initialization completed; an exception that ends the call gives it to the
  // full-expression there ([except.ctor]/2's order; unwindParam).
  struct ParamPos { u32 alloc, n; };
  Vec<ParamPos> paramPos;
  // The cells of class prvalues; an uninitialized one is where an unsigned char member
  // carries an erroneous value ([basic.indet]/2).
  Vec<Cell> objCells;
  // S88: the padding ranges of class prvalues (Val::padFrom)
  Vec<ObjPad> objPads;
  // the paths of the objects whose constructors and destructors set records of the dynamic type
  // (Val::objFrom of a Dyn)
  Vec<u32> dynPaths;
  // the construction states of the allocations' subobjects (Alloc::states)
  Vec<StateEntry> stateEntries;
  // S61: the entries of Alloc::ended (their `st` unused), paths in `statePaths`
  Vec<StateEntry> endedEntries;
  Vec<u32> statePaths;
  // S69: the links of the storage roots' lists of region allocations (Alloc::regions)
  Vec<RegionLink> regionLinks;
  // S81: the entries of Alloc::pads
  Vec<PadEntry> padEntries;
  Val thisVal;      // the value of `this` in the member function running ([expr.prim.this]/1)
  // In the lists of an initialization by an inherited constructor (TK::Inherit): that constructor's
  // definition and its parameters, already initialized ([class.inhctor.init]/1; Ctx.inherited).
  const TFun* inhFun = nullptr;
  const Vec<u32>* inhParams = nullptr;
  // In a function returning a class: the object its return statement initializes, the result
  // object of the call ([dcl.init.general]/16, [stmt.return]/2).
  bool hasResult = false;
  Loc resultLoc;
  const Layouts& L;

  Machine(const Target& tg, const Program& p, Types& ty) : t(tg), prog(p), types(ty), L(p.layouts) {}

  TypeId strType(Basic b, u32 n) { return types.array(true, types.basic(b), n); }

  bool stop(const char* kind, const char* msg) {
    if (!stopped) {
      stopped = true;
      snprintf(stopMsg, sizeof stopMsg, "%s: %s", kind, msg);
    }
    return false;
  }
  bool ub(const char* rule, const char* msg) {
    char m[400];
    snprintf(m, sizeof m, "%s %s", msg, rule);
    return stop("undefined", m);
  }
  bool internal(const char* msg) { return stop("internal", msg); }
  // In the constant mode: the evaluation is not a core constant expression, by the rule `r` (notConst in Machine.lean).
  bool notConst(NotConst r, const char* m = "") {
    if (!stopped) {
      stopped = true;
      cwhy = r;
      snprintf(cmsg, sizeof cmsg, "%s", m);
      snprintf(stopMsg, sizeof stopMsg, "notconst: %s", m);
    }
    return false;
  }
  // The definition of a function: the program's (Program.def?), in the constant mode the snapshot's at the point.
  const TFun* defn(lookup::FunId f) const { return cq ? cq->def(f) : prog.def(f); }
  // Whether an object of the type is or has an object of class type (Ty.hasClass in Machine.lean).
  bool hasClass(TypeId ty) const {
    for (u32 k = 0; k < 64 && types[ty].kind == TyKind::Array; k++) ty = types[ty].inner;
    return types[ty].kind == TyKind::Class;
  }
  // In the constant mode, whether the allocation is an object whose lifetime did not begin within the evaluation
  // (outsideOf in Machine.lean).
  const Outside* outsideOf(u32 a) const {
    for (u32 i = 0; cq && i < outside.n; i++)
      if (outside[i].alloc == a) return &outside[i];
    return nullptr;
  }
  // [expr.const.core]/2 (S52; checkConstRead in Machine.lean): "an lvalue-to-rvalue conversion unless it is applied to
  // ... a non-volatile glvalue that refers to an object that is usable in constant expressions, or a non-volatile
  // glvalue of literal type that refers to a non-volatile object whose lifetime began within the evaluation of E": a read
  // of an object whose lifetime did not begin within the evaluation and that is not usable; a reference that is not is
  // treated as binding to an unspecified object (/9), a temporary not usable is not of a const-qualified type
  // ([expr.const.init]/8).
  bool isUnspec(u32 a) const {
    for (u32 i = 0; i < cunspec.n; i++)
      if (cunspec[i].alloc == a) return true;
    return false;
  }
  // dynUnknownAt in Machine.lean (S56): whether the dynamic type of the object in allocation `a` is constexpr-unknown
  // ([expr.const.core]/9): 1 where /9's letter makes it so (named by an id-expression of the evaluation, or the unspecified
  // object of a reference), 2 for an object reached only through a usable pointer value or reference (S50's [I]), 0 if not.
  int dynUnknownAt(u32 a) const {
    if (isUnspec(a)) return 1;
    const Outside* o = outsideOf(a);
    if (!o || o->usable) return 0;
    return o->named ? 1 : 2;
  }
  bool constRead(const Loc& l) {
    // S56: the unspecified object a reference not usable is treated as binding to
    if (isUnspec(l.alloc)) return notConst(NotConst::UnknownRef);
    const Outside* o = outsideOf(l.alloc);
    if (!o || o->usable) return true;
    if (types[allocs[l.alloc].ty].kind == TyKind::Ref && l.pathN == 0) return notConst(NotConst::UnknownRef);
    return notConst(o->o.temp.v != NONE ? NotConst::ReadTemp : NotConst::Read);
  }
  // std::terminate ([except.terminate]) in the situation the message names.
  bool terminate(const char* msg) { return stop("terminate", msg); }
  // Whether an execution that stopped destroys the objects of a frame at call depth `d` on its way: an
  // exception in flight whose unwinding reaches that frame ([except.ctor]/1, /2; unwinds).
  bool unwinds(u32 d) const { return !stopped && exc.active && d >= exc.depth; }
  // Runs the cleanup `f` on the way of the exception in flight, which it leaves as it was (an exception
  // the cleanup throws and handles is its own); the exception goes on.
  template <class F>
  bool cleanup(F f) {
    Exc saved = exc;
    exc = Exc{};
    if (!f()) return false;
    exc = saved;
    return false;
  }
  // The situations of std::terminate the search for a handler ends in ([except.terminate]/1).
  static constexpr const char* termNoHandler = "no handler matches the exception ([except.handle]/8)";
  static constexpr const char* termNothrow =
      "the search for a handler leaves the body of a function with a non-throwing exception specification ([except.handle]/7)";
  static constexpr const char* termInit =
      "the initialization of a non-block variable with static storage duration exits via an exception ([basic.start.dynamic]/8)";
  static constexpr const char* termMechanism =
      "the initialization of a handler's variable, which the exception handling mechanism invokes, exits via an exception ([except.throw]/9)";
  except::Tables excTables() const { return except::Tables{&prog.excClasses, &prog.excBases}; }
  // The first handler of the try block `sid` that matches an exception object of type `e`
  // ([except.handle]/3, /4; Catch.select).
  bool select(u32 sid, TypeId e, u32& k, except::Conv& conv) const {
    const TStmt& s = prog.stmts[sid];
    except::Tables tab = excTables();
    for (u32 i = 0; i < s.hN; i++) {
      const THandler& h = prog.handlers[s.hFrom + i];
      if (except::handles(types, tab, h.any, h.ty, e, conv)) {
        k = i;
        return true;
      }
    }
    return false;
  }
  bool throwTo(u32 a, u32 g, u32 d, const char* term) {
    exc = Exc{true, a, g, d, term};
    return false;
  }
  // Throwing the exception object at allocation `a` ([except.throw]/2; raise in Machine.lean): the
  // search for the nearest handler that matches, among the guards, newest first, decides where control
  // goes and how far the stack is unwound on the way.
  bool raise(u32 a) {
    TypeId e = allocs[a].ty;
    for (u32 i = guards.n; i > 0; i--) {
      const Guard& g = guards[i - 1];
      u32 k;
      except::Conv conv;
      switch (g.kind) {
        case GK::Try:
          if (select(g.stmt, e, k, conv)) return throwTo(a, i - 1, 0, nullptr);
          break;
        case GK::Nothrow: return throwTo(a, i - 1, g.own ? g.depth : g.depth + 1, termNothrow);
        case GK::Mechanism: return throwTo(a, i - 1, g.depth + 1, termMechanism);
        case GK::Init: return prog.unwindUncaught ? throwTo(a, i - 1, 0, termInit) : terminate(termInit);
      }
    }
    return prog.unwindUncaught ? throwTo(a, NONE, 0, termNoHandler) : terminate(termNoHandler);
  }
  // The guard `g`, just removed, received the outcome of what it guarded: an exception for which it
  // invokes std::terminate does so (terminateAt).
  bool terminateAt(u32 g, bool good) {
    if (good || stopped || !exc.active || exc.guard != g) return good;
    if (!exc.term) return internal("an exception for a handler at a guard that has none");
    return terminate(exc.term);
  }
  // [except.ctor]/3: the subobject at `l`, of type `ty`, of the object the innermost list of
  // initializations in progress initializes, is known to be initialized and its initialization complete
  // (TK::Done); those within it are destroyed with it, by its destruction (knownDone).
  void knownDone(const Loc& l, TypeId ty, bool complete) {
    if (knownMarks.n == 0) return;
    u32 mark = knownMarks[knownMarks.n - 1], w = mark;
    for (u32 i = mark; i < known.n; i++) {
      const Loc& x = known[i].l;
      bool inner = x.alloc == l.alloc && x.pathN > l.pathN;
      for (u32 k = 0; inner && k < l.pathN; k++) inner = x.path[k] == l.path[k];
      if (!inner) known[w++] = known[i];
    }
    known.n = w;
    known.push(Known{l, ty, complete});
  }
  // An initialization of an object by a list: the subobjects it records as known to be initialized are
  // destroyed, the last completed first, when an exception terminates it ([except.ctor]/3; initKnown).
  template <class F>
  bool initKnown(F f) {
    knownMarks.push(known.n);
    bool good = f();
    u32 mark = knownMarks[knownMarks.n - 1];
    knownMarks.n--;
    if (!good && unwinds(callDepth)) {
      Exc saved = exc;
      exc = Exc{};
      bool ok = true;
      for (u32 i = known.n; ok && i > mark; i--) {
        Known k = known[i - 1];
        ok = destroyObj(k.l, k.ty, k.complete);
      }
      known.n = mark;
      if (!ok) return false;
      exc = saved;
      return false;
    }
    known.n = mark;
    return good;
  }
  u32 scalarCount(TypeId ty) const { return L.cellCount(types, ty); }
  // The type of the object at `path`.
  TypeId typeAt(TypeId ty, const u32* path, u32 n) const { return L.typeAt(types, ty, path, n); }
  // Index of the first scalar of the object at `path`.
  u32 cellIndex(TypeId ty, const u32* path, u32 n) const { return L.cellIndex(types, ty, path, n); }
  u32 arrayLen(TypeId ty) const { return types[ty].kind == TyKind::Array ? types[ty].bound : 1; }
  bool isArrayOrClass(TypeId ty) const { return types[ty].kind == TyKind::Array || types[ty].kind == TyKind::Class; }
  u64 sizeOf(TypeId ty) const {
    u64 sz, al;
    L.sizeAlign(t, types, ty, sz, al);
    return sz;
  }
  u64 alignOf(TypeId ty) const {
    u64 sz, al;
    L.sizeAlign(t, types, ty, sz, al);
    return al;
  }

  bool tick() {
    // in the constant mode, a stop of a check ends the evaluation at its next step (S52)
    if (cq && stopped) return false;
    if (steps >= stepLimit) return stop("limit", "step limit exceeded");
    steps++;
    reads.n = 0;
    writes.n = 0;
    return true;
  }

  // The cells of a zero-initialized object ([dcl.init.general]/5): every scalar zero; in a union
  // the first member zero-initialized and active, the others without a value (zeroList in
  // Machine.lean).
  void zeroCells(TypeId ty, Vec<Cell>& out, u32 fuel = 1000, bool nv = false) const {
    if (fuel == 0) return;
    const Type& x = types[ty];
    if (x.kind == TyKind::Array) {
      for (u32 i = 0; i < x.bound; i++) zeroCells(x.inner, out, fuel - 1);
    } else if (x.kind == TyKind::Class) {
      const ClassLayout* c = L.cls(x.cls);
      if (!c) return;
      if (c->isUnion) {
        if (c->membersN == 0) {
          out.push(Cell{false, Val()});
          return;
        }
        out.push(Cell{true, intVal(0)});
        zeroCells(L.member(*c, 0), out, fuel - 1);
        for (u32 k = 1; k < c->membersN; k++)
          for (u32 j = L.cellCount(types, L.member(*c, k)); j > 0; j--) out.push(Cell{false, Val()});
      } else {
        // zero-initialization does not begin the lifetime of an object: no dynamic type yet; a base
        // class subobject's non-virtual part, and a most derived object's virtual base class
        // subobjects too ([dcl.init.general]/5; zeroListS in Machine.lean)
        if (c->vptr) out.push(Cell{false, Val()});
        for (u32 k = 0; k < c->membersN; k++)
          if (!c->isVirtualSlot(k)) zeroCells(L.member(*c, k), out, fuel - 1, k < c->nbases);
        if (!nv)
          for (u32 j = 0; j < c->vbasesN; j++) zeroCells(types.classT(L.vbase(*c, j)), out, fuel - 1, true);
      }
    } else {
      out.push(Cell{true, zeroOf(ty)});
    }
  }
  // The path from an object of the dynamic class `id` down its primary bases to the subobject with a
  // virtual table pointer of its own, whose first cell records the dynamic type (recordPath in
  // Types.lean), appended to `l`.
  void recordPath(lookup::ClassId id, Loc& l) const {
    for (u32 fuel = 1000; fuel > 0; fuel--) {
      const ClassLayout* c = L.cls(id);
      if (!c || c->vptr || c->primary == NONE || l.pathN >= kMaxPath) return;
      l.path[l.pathN++] = c->primary;
      id = types[L.member(*c, c->primary)].cls;
    }
  }
  // The record of the dynamic type of the object at `l` of a polymorphic class, in the first cell of
  // the subobject down its primary bases with a virtual table pointer of its own: the class, the
  // phase, in `q` the path from the object of that class to the record's subobject, and in `o` (when
  // given) that object's path; false outside its lifetime when no construction or destruction is under
  // way (readDyn in Machine.lean).
  bool readDyn(const Loc& l, lookup::ClassId& c, DynPhase& ph, Ptr& q, Loc* o = nullptr) const {
    const Alloc& a = allocs[l.alloc];
    Loc r = l;
    TypeId at = typeAt(a.ty, l.path, l.pathN);
    if (types[at].kind == TyKind::Class) recordPath(types[at].cls, r);
    const Cell& x = cells[a.cellFrom + L.cellIndex(types, a.ty, r.path, r.pathN)];
    if (!x.init || x.v.kind != VK::Dyn) return false;
    c = x.v.dcls;
    ph = x.v.phase;
    q = x.v.p;
    if (o) {
      o->alloc = l.alloc;
      o->pathN = x.v.objN;
      for (u32 i = 0; i < x.v.objN && i < kMaxPath; i++) o->path[i] = dynPaths[x.v.objFrom + i];
    }
    return true;
  }
  // Record `c` in phase `ph` as the dynamic type in each record of the object at `l`, at the paths
  // `owners` (each its length, then its steps), each with its own path, or with `end` end the records:
  // a step of a constructor's or destructor's plan, not an access of the object (setDyn).
  void setDyn(const Loc& l, lookup::ClassId c, DynPhase ph, const u32* owners, u32 n, bool end = false) {
    const Alloc& a = allocs[l.alloc];
    u32 objFrom = dynPaths.n;
    if (!end)
      for (u32 i = 0; i < l.pathN; i++) dynPaths.push(l.path[i]);
    for (u32 i = 0; i < n;) {
      u32 len = owners[i++];
      Loc r = l;
      Val v;
      v.kind = VK::Dyn;
      v.dcls = c;
      v.phase = ph;
      v.objFrom = objFrom;
      v.objN = l.pathN;
      for (u32 j = 0; j < len && i < n; j++, i++) {
        if (r.pathN < kMaxPath) r.path[r.pathN++] = owners[i];
        if (v.p.pathN < kMaxPath) v.p.path[v.p.pathN++] = owners[i];
      }
      if (L.anyVirtual) {
        u32 p[kMaxPath], pn;
        if (L.canon(types, a.ty, r.path, r.pathN, p, pn, kMaxPath)) {
          for (u32 q = 0; q < pn; q++) r.path[q] = p[q];
          r.pathN = pn;
        }
      }
      Cell& x = cells[a.cellFrom + L.cellIndex(types, a.ty, r.path, r.pathN)];
      x = Cell{};
      if (end) continue;
      x.init = true;
      x.v = v;
    }
  }
  // Whether class `d` is class `b` or derived from it, by the base classes of the layouts
  // (derivesFrom).
  bool derivesFrom(lookup::ClassId d, lookup::ClassId b, u32 fuel = 1000) const {
    if (fuel == 0) return false;
    if (d == b) return true;
    const ClassLayout* c = L.cls(d);
    if (!c) return false;
    for (u32 k = 0; k < c->nbases; k++)
      if (derivesFrom(types[L.member(*c, k)].cls, b, fuel - 1)) return true;
    return false;
  }
  // A conversion of a pointer (`ptr`) or a glvalue designating the object at `l` of class `cls` to a
  // virtual base class of `cls`, or a base class of one: undefined unless the object is within its
  // lifetime or its period of construction or destruction ([conv.ptr]/3, [basic.life]/7, /8), which the
  // record of its dynamic type says; or before `cls`'s constructor has begun when a derived class's has
  // ([class.cdtor]/3; checkVirtual in Machine.lean).
  bool checkVirtual(const Loc& l, lookup::ClassId cls, bool ptr) {
    if (constPhase) return true;
    lookup::ClassId d;
    DynPhase ph;
    Ptr q;
    // S74: an object a reuse of its storage ended (endedCase, [basic.life]/7, /8) as outside its lifetime; a subobject of a partly
    // reused one a stop (checkVirtual in Machine.lean)
    int ec = allocs[l.alloc].live ? endedCase(l) : 0;
    if (ec == 2) return partlyStop();
    if (!allocs[l.alloc].live || ec == 1 || !readDyn(l, d, ph, q)) {
      if (ptr) return ub("[conv.ptr]/3, [basic.life]/7", "a pointer to an object outside its lifetime converted to a pointer to a virtual base class or a base class of one");
      return ub("[basic.life]/8", "a glvalue for an object outside its lifetime converted to a virtual base class or a base class of one");
    }
    if (ph == DynPhase::Started && !(d == cls) && derivesFrom(d, cls))
      return ub("[class.cdtor]/3", "a conversion to a virtual base class through a base class subobject whose construction has not started");
    return true;
  }
  // The subobject reached from the one at `l`, of class `cls`, by its member or base class subobject `k`
  // (stepTo in Machine.lean): through the place of a virtual base class, its subobject in the most
  // derived object, for an object within its lifetime or its period of construction or destruction.
  bool stepTo(const Loc& l, lookup::ClassId cls, u32 k, bool ptr, Loc& out) {
    const ClassLayout* c = L.cls(cls);
    if (c && (c->isVirtualSlot(k) || k >= c->membersN) && !checkVirtual(l, cls, ptr)) return false;
    return extend(l, &k, 1, out);
  }
  // The path of base-specifiers `p` from class `cls` passes through a virtual one (crossesVirtual).
  bool crossesVirtual(lookup::ClassId cls, const u32* p, u32 n) const {
    for (u32 i = 0; i < n; i++) {
      const ClassLayout* c = L.cls(cls);
      if (!c || p[i] >= c->membersN) return false;
      if (c->isVirtualSlot(p[i])) return true;
      cls = types[L.member(*c, p[i])].cls;
    }
    return false;
  }
  // The base class subobjects of the object at `l` of class `cls`, with their classes: those of its
  // non-virtual part, depth first, then its virtual base class subobjects and theirs (baseSubobjects).
  void nvSubs(const Loc& l, lookup::ClassId cls, Vec<Loc>& locs, Vec<lookup::ClassId>& cs, u32 fuel) {
    const ClassLayout* c = L.cls(cls);
    if (!c || fuel == 0) return;
    for (u32 k = 0; k < c->nbases; k++) {
      if (c->isVirtualSlot(k)) continue;
      Loc s;
      if (!extend(l, &k, 1, s)) return;
      locs.push(s);
      cs.push(types[L.member(*c, k)].cls);
      nvSubs(s, types[L.member(*c, k)].cls, locs, cs, fuel - 1);
    }
  }
  // [class.cdtor]/3 (checkVirtualAll): a conversion of a pointer to the object at `l` of class `cls` to
  // a pointer to a virtual base class `b` of it or a base class of one: the construction of `cls` and of
  // each of its base classes derived from `b` has begun and their destruction has not ended.
  bool checkVirtualAll(const Loc& l, lookup::ClassId cls, lookup::ClassId b) {
    if (!checkVirtual(l, cls, true)) return false;
    Vec<Loc> locs;
    Vec<lookup::ClassId> cs;
    nvSubs(l, cls, locs, cs, 100);
    if (const ClassLayout* c = L.cls(cls))
      for (u32 j = 0; j < c->vbasesN; j++) {
        u32 k = c->membersN + j;
        Loc s;
        if (!extend(l, &k, 1, s)) break;
        locs.push(s);
        cs.push(L.vbase(*c, j));
        nvSubs(s, L.vbase(*c, j), locs, cs, 100);
      }
    bool good = true;
    for (u32 i = 0; i < locs.n && good; i++) {
      const ClassLayout* sc = L.cls(cs[i]);
      if (!(cs[i] == b) && derivesFrom(cs[i], b) && sc && sc->dynamic) good = checkVirtual(locs[i], cs[i], true);
    }
    free(locs.p);
    free(cs.p);
    return good;
  }
  // ---- construction states (MODEL.md 9.1; stateOf and the checks after it in Machine.lean) ----
  // The entry of the subobject at the first `n` steps of `path` of the allocation, if it has one.
  bool stateEntry(u32 alloc, const u32* path, u32 n, CState& st) const {
    for (u32 i = allocs[alloc].states; i != NONE; i = stateEntries[i].next) {
      const StateEntry& e = stateEntries[i];
      if (e.pathN != n) continue;
      bool same = true;
      for (u32 j = 0; j < n && same; j++) same = statePaths[e.pathFrom + j] == path[j];
      if (same) {
        st = e.st;
        return true;
      }
    }
    return false;
  }
  // Whether step `i` of `l`'s path goes to a base class subobject (baseStep).
  bool baseStep(const Loc& l, u32 i) const {
    u32 m = membersAt(l, i);
    return m != NONE && (l.path[i] < basesAt(l, i) || l.path[i] >= m);
  }
  // The state of a subobject without an entry of its own, from that of the object it is a direct
  // subobject of (inheritState).
  static CState inheritState(bool base, CState s) {
    if (s == CState::Unconstructed) return s;
    if (s == CState::Started) return base ? CState::Constructed : CState::Unconstructed;
    if (s == CState::Destructed) return s;
    return CState::Constructed;
  }
  // The construction state of the subobject at `l` (by its canonical path): false where neither it nor
  // an object containing it has an entry (stateOf).
  bool stateOf(const Loc& l, CState& out) const {
    if (allocs[l.alloc].states == NONE) return false;
    CState cur = CState::Constructed;
    bool has = stateEntry(l.alloc, l.path, 0, cur);
    for (u32 i = 0; i < l.pathN; i++) {
      CState e;
      if (stateEntry(l.alloc, l.path, i + 1, e)) {
        cur = e;
        has = true;
      } else if (has) {
        cur = inheritState(baseStep(l, i), cur);
      }
    }
    out = cur;
    return has;
  }
  // The most derived object ([intro.object]/6) the subobject at `l` is in, of the array object or other object
  // at the first `q` steps of its path: those steps extended through the elements of arrays (mostDerivedAt).
  u32 mostDerivedAt(const Loc& l, u32 q) const {
    while (q < l.pathN && types[typeAt(allocs[l.alloc].ty, l.path, q)].kind == TyKind::Array) q++;
    return q;
  }
  // [dcl.type.cv]/4, [basic.type.qualifier]/1: whether the subobject at `l` (by its canonical path) is part of a
  // const object whose const semantics are in effect: of its complete object if that is one (Alloc::isConst),
  // or of a member of a const-qualified type on the path (Layouts::isConstMember); not while the most derived
  // object of that const object is under construction or destruction ([class.ctor.general]/4, [class.dtor]/5),
  // by its construction state: in effect where it is constructed or none is tracked (constInEffect).
  bool constInEffect(const Loc& l) const {
    auto settled = [&](u32 q) {
      Loc m = l;
      m.pathN = mostDerivedAt(l, q);
      CState st;
      return !stateOf(m, st) || st == CState::Constructed;
    };
    if (allocs[l.alloc].isConst && settled(0)) return true;
    for (u32 n = 0; n < l.pathN; n++) {
      TypeId at = typeAt(allocs[l.alloc].ty, l.path, n);
      if (types[at].kind != TyKind::Class) continue;
      const ClassLayout* c = L.cls(types[at].cls);
      if (c && L.isConstMember(*c, l.path[n]) && settled(n + 1)) return true;
    }
    return false;
  }
  // The complete object of allocation `a` is a const object from now on, its initialization complete
  // ([dcl.type.cv]/4; setConst); markConst for the object `o` if semantic analysis recorded it as one.
  void setConst(u32 a) { allocs[a].isConst = true; }
  void markConst(Obj o, u32 a) {
    // S77: and the alignment its alignment-specifiers give it (Program::alignObjs, Alloc::declAlign; markConst in Machine.lean)
    for (u32 i = prog.alignObjs.n; i > 0; i--)
      if (prog.alignObjs[i - 1] == o) {
        allocs[a].declAlign = prog.alignVals[i - 1];   // the latest, as Lean's lookup on its list
        break;
      }
    for (u32 i = 0; i < prog.constObjs.n; i++)
      if (prog.constObjs[i] == o) {
        setConst(a);
        return;
      }
  }
  // The subobject at `l` enters state `st`: a step of semantic analysis's (setStateAt).
  void setStateAt(const Loc& l, CState st) {
    for (u32 i = allocs[l.alloc].states; i != NONE; i = stateEntries[i].next) {
      StateEntry& e = stateEntries[i];
      if (e.pathN != l.pathN) continue;
      bool same = true;
      for (u32 j = 0; j < l.pathN && same; j++) same = statePaths[e.pathFrom + j] == l.path[j];
      if (same) {
        e.st = st;
        return;
      }
    }
    StateEntry e{allocs[l.alloc].states, statePaths.n, l.pathN, st};
    for (u32 j = 0; j < l.pathN; j++) statePaths.push(l.path[j]);
    stateEntries.push(e);
    allocs[l.alloc].states = stateEntries.n - 1;
  }
  // The entries of the subobjects strictly inside the one at the first `n` steps of `l`'s path go: a
  // new union member object (setActive).
  void clearStatesBelow(const Loc& l, u32 n) {
    u32* link = &allocs[l.alloc].states;
    while (*link != NONE) {
      StateEntry& e = stateEntries[*link];
      bool below = e.pathN > n;
      for (u32 j = 0; j < n && below; j++) below = statePaths[e.pathFrom + j] == l.path[j];
      if (below) *link = e.next;
      else link = &e.next;
    }
  }
  // S61: the entries of Alloc::ended strictly inside the object at the first `n` steps of `l`'s path go, as its states.
  void clearEndedBelow(const Loc& l, u32 n) {
    // S69: and Alloc::reused, Alloc::partly with them
    u32* heads[4] = {&allocs[l.alloc].ended, &allocs[l.alloc].reused, &allocs[l.alloc].partly, &allocs[l.alloc].unbegun};
    for (u32* link : heads)
      while (*link != NONE) {
        StateEntry& e = endedEntries[*link];
        bool below = e.pathN > n;
        for (u32 j = 0; j < n && below; j++) below = statePaths[e.pathFrom + j] == l.path[j];
        if (below) *link = e.next;
        else link = &e.next;
      }
  }
  // S88 (belowUnion in Machine.lean): whether the subobject at the entry path `q` (`qn` steps) is strictly below a union subobject of
  // the object at `l` (or of it, if it is a union).
  bool belowUnionAt(const Loc& l, const u32* q, u32 qn) const {
    if (qn <= l.pathN) return false;
    for (u32 j = 0; j < l.pathN; j++)
      if (q[j] != l.path[j]) return false;
    const Alloc& a = allocs[l.alloc];
    for (u32 j = l.pathN; j < qn; j++) {
      TypeId at = typeAt(a.ty, q, j);
      if (types[at].kind == TyKind::Class) {
        const ClassLayout* c = L.cls(types[at].cls);
        if (c && c->isUnion) return true;
      }
    }
    return false;
  }
  // S88 (beginNested in Machine.lean): a class value stored at `l`: the construction states, ends of lifetimes and vacant places of the
  // objects strictly below each of its union subobjects go ([class.copy.ctor]/16, [class.copy.assign]/13: the objects nested within the
  // source are identified or created in the destination and their lifetimes begin).
  void beginNested(const Loc& l) {
    u32 q[kMaxPath];
    auto gone = [&](u32 from, u32 n) {
      if (n > kMaxPath) return false;
      for (u32 j = 0; j < n; j++) q[j] = statePaths[from + j];
      return belowUnionAt(l, q, n);
    };
    for (u32* link = &allocs[l.alloc].states; *link != NONE;) {
      StateEntry& e = stateEntries[*link];
      if (gone(e.pathFrom, e.pathN)) *link = e.next;
      else link = &e.next;
    }
    Alloc& al = allocs[l.alloc];
    u32* heads[5] = {&al.ended, &al.vacant, &al.reused, &al.partly, &al.unbegun};
    for (u32* link : heads)
      while (*link != NONE) {
        StateEntry& e = endedEntries[*link];
        if (gone(e.pathFrom, e.pathN)) *link = e.next;
        else link = &e.next;
      }
  }
  // S62: the entries of Alloc::vacant strictly inside the object at the first `n` steps of `l`'s path go, as Alloc::ended's;
  // with `at`, also the one at it.
  void clearVacantBelow(const Loc& l, u32 n, bool at = false) {
    u32* link = &allocs[l.alloc].vacant;
    while (*link != NONE) {
      StateEntry& e = endedEntries[*link];
      bool below = at ? e.pathN >= n : e.pathN > n;
      for (u32 j = 0; j < n && below; j++) below = statePaths[e.pathFrom + j] == l.path[j];
      if (below) *link = e.next;
      else link = &e.next;
    }
  }
  // S62: an entry of Alloc::vacant at or above `l`'s path (`exact`: at it).
  bool vacantAt(const Loc& l, bool exact) const {
    for (u32 i = allocs[l.alloc].vacant; i != NONE; i = endedEntries[i].next) {
      const StateEntry& e = endedEntries[i];
      if (e.pathN > l.pathN || (exact && e.pathN != l.pathN)) continue;
      bool same = true;
      for (u32 j = 0; j < e.pathN && same; j++) same = statePaths[e.pathFrom + j] == l.path[j];
      if (same) return true;
    }
    return false;
  }
  // S61 (endedAlong): an entry of Alloc::ended at or above `l`'s path.
  bool endedAlong(const Loc& l) const {
    for (u32 i = allocs[l.alloc].ended; i != NONE; i = endedEntries[i].next) {
      const StateEntry& e = endedEntries[i];
      if (e.pathN > l.pathN) continue;
      bool same = true;
      for (u32 j = 0; j < e.pathN && same; j++) same = statePaths[e.pathFrom + j] == l.path[j];
      if (same) return true;
    }
    return false;
  }
  // S61: [basic.life]/8 for an access to an object whose lifetime an explicit destructor call or a pseudo-destructor call
  // ended, or to a subobject of one (checkEnded).
  bool checkEnded(const Loc& l) {
    int ec = endedCase(l);
    if (ec == 2) return partlyStop();
    if (ec == 1) {
      // S71: a subobject whose lifetime implicit object creation did not begin (Alloc::unbegun)
      if (listHas(allocs[l.alloc].unbegun, l.path, l.pathN, true))
        return ub("[basic.life]/8", "access to a subobject, or an object within one, of an object implicit object creation created, which is not of an implicit-lifetime type, or a reference member, and whose lifetime implicit object creation did not begin ([intro.object]/13's note, [basic.life]/3), no placement new-expression having created it");
      // S62: a place a placement new-expression left without an object (Alloc::vacant)
      if (vacantAt(l, false))
        return ub("[basic.life]/8", "access to an object whose storage a placement new-expression reused, its initialization having ended by an exception");
      // S69: storage a placement new-expression's object not nested within it reused (Alloc::reused)
      if (listHas(allocs[l.alloc].reused, l.path, l.pathN, true)) {
        // S80: also through a glvalue of a character type (before S80 a stop): an element of an array of unsigned char providing
        // storage for the new object ends its lifetime ([basic.life]/2, [intro.object]/3, /4; MODEL.md 9.1's S80 [I])
        return ub("[basic.life]/2, /8", "access to an object whose storage a placement new-expression reused for an object not nested within it: its lifetime has ended, and the glvalue does not refer to the new object, which does not transparently replace it ([basic.life]/9, /10)");
      }
      return ub("[basic.life]/8", "access to an object after an explicit destructor call or a pseudo-destructor call ended its lifetime");
    }
    return true;
  }
  // S61 (endedWithin): the first entry of Alloc::ended at or below (`strict`: below) `l`'s path whose object is of class
  // type and not within a member of a union.
  bool endedWithin(const Loc& l, bool strict, Loc& q) const {
    // S74: the object at `l` itself first where it has an entry (endedWithin in Machine.lean)
    if (!strict && types[typeAt(allocs[l.alloc].ty, l.path, l.pathN)].kind == TyKind::Class &&
        listHas(allocs[l.alloc].ended, l.path, l.pathN, false)) {
      q = l;
      return true;
    }
    for (u32 i = allocs[l.alloc].ended; i != NONE; i = endedEntries[i].next) {
      const StateEntry& e = endedEntries[i];
      if (e.pathN < l.pathN || (strict && e.pathN == l.pathN) || e.pathN > kMaxPath) continue;
      bool same = true;
      for (u32 j = 0; j < l.pathN && same; j++) same = statePaths[e.pathFrom + j] == l.path[j];
      if (!same) continue;
      q.alloc = l.alloc;
      q.pathN = e.pathN;
      for (u32 j = 0; j < e.pathN; j++) q.path[j] = statePaths[e.pathFrom + j];
      if (types[typeAt(allocs[l.alloc].ty, q.path, q.pathN)].kind != TyKind::Class) continue;
      bool inUnion = false;
      for (u32 j = l.pathN; j < q.pathN && !inUnion; j++) inUnion = unionAt(q, j);
      if (!inUnion) return true;
    }
    return false;
  }
  // S61 (checkDestroyEnded, MODEL.md 9.1 [I]): the destruction of the object at `l` destroys an object of class type whose
  // lifetime an explicit destructor call ended: [class.dtor]/18, and [basic.life]/11 for a non-trivial destructor.
  bool checkDestroyEnded(const Loc& l, bool strict = false) {
    if (allocs[l.alloc].ended == NONE) return true;
    Loc q;
    if (!endedWithin(l, strict, q)) return true;
    // S71: a subobject whose lifetime implicit object creation did not begin (Alloc::unbegun)
    if (listHas(allocs[l.alloc].unbegun, q.path, q.pathN, false))
      return ub("[basic.life]/7", "the destruction of an object destroys a subobject, not of an implicit-lifetime type, whose lifetime implicit object creation did not begin ([intro.object]/13's note): its destructor is called for an object outside its lifetime");
    // S62: a place a placement new-expression left without an object (Alloc::vacant): [basic.life]/11; for a trivial
    // destructor [class.dtor]/18 read as for an explicit destructor call's (MODEL.md 9.1 [I])
    if (vacantAt(q, true)) {
      if (needsDtor(typeAt(allocs[l.alloc].ty, q.path, q.pathN)))
        return ub("[basic.life]/11", "an object of a class with a non-trivial destructor is destroyed where no object of its type occupies the storage, a placement new-expression's initialization there having ended by an exception");
      return ub("[class.dtor]/18", "an object is destroyed where no object of its type occupies the storage, a placement new-expression's initialization there having ended by an exception, its trivial destructor invoked (MODEL.md 9.1 [I])");
    }
    // S69: storage a placement new-expression's object not nested within it reused (Alloc::reused)
    if (listHas(allocs[l.alloc].reused, q.path, q.pathN, false)) {
      if (needsDtor(typeAt(allocs[l.alloc].ty, q.path, q.pathN)))
        return ub("[basic.life]/11", "an object of a class with a non-trivial destructor is destroyed where no object of its type occupies the storage, a placement new-expression having reused it for an object not nested within it");
      return ub("[class.dtor]/18", "an object is destroyed whose lifetime ended when a placement new-expression reused its storage for an object not nested within it ([basic.life]/2), its trivial destructor invoked (MODEL.md 9.1 [I])");
    }
    if (needsDtor(typeAt(allocs[l.alloc].ty, q.path, q.pathN)))
      return ub("[class.dtor]/18, [basic.life]/11", "an object of a class with a non-trivial destructor whose lifetime an explicit destructor call ended is destroyed again");
    return ub("[class.dtor]/18", "an object whose lifetime an explicit destructor call ended is destroyed again, its trivial destructor invoked (MODEL.md 9.1 [I])");
  }
  // S61 (endLifetime): the end of the lifetime of the object at `l` an explicit destructor call (once the destructor
  // completes) or a pseudo-destructor call gives: the active member of a union leaves the union without an active member
  // (endActive), one that is not active is no object; any other object gets its entry in Alloc::ended.
  void endLifetime(const Loc& l) {
    const Alloc& a = allocs[l.alloc];
    for (u32 n = l.pathN; n > 0; n--) {
      if (!unionAt(l, n - 1)) continue;
      if (n == l.pathN) {
        const Cell& c = cells[a.cellFrom + cellIndex(a.ty, l.path, n - 1)];
        if (c.init && c.v.i == l.path[n - 1]) endActive(l, n - 1);
        return;
      }
      break;
    }
    for (u32 i = a.ended; i != NONE; i = endedEntries[i].next) {
      const StateEntry& e = endedEntries[i];
      if (e.pathN != l.pathN) continue;
      bool same = true;
      for (u32 j = 0; j < l.pathN && same; j++) same = statePaths[e.pathFrom + j] == l.path[j];
      if (same) return;
    }
    StateEntry e{a.ended, statePaths.n, l.pathN, CState::Destructed};
    for (u32 j = 0; j < l.pathN; j++) statePaths.push(l.path[j]);
    endedEntries.push(e);
    allocs[l.alloc].ended = endedEntries.n - 1;
  }
  // S62: the entries of the list from `head` in `pool` at or below `l`'s path go (reuseAt).
  void dropAtOrBelow(u32* head, Vec<StateEntry>& pool, const Loc& l) {
    while (*head != NONE) {
      StateEntry& e = pool[*head];
      bool below = e.pathN >= l.pathN;
      for (u32 j = 0; j < l.pathN && below; j++) below = statePaths[e.pathFrom + j] == l.path[j];
      if (below) *head = e.next;
      else head = &e.next;
    }
  }
  // S62 (placeTarget in Machine.lean): the object a placement new-expression's placement argument `p` points to, of the
  // allocated type `ty` (ignoring cv), that the new object can replace in the subset: a complete object, or a subobject
  // that is not potentially-overlapping whose containing object is within its lifetime ([intro.object]/2, [basic.life]/9,
  // /10), not under construction or destruction; in the constant mode each other case is [expr.const.core]/2's bullet
  // (NotConst::PlacementNew), at run time a stop naming it, but a const complete object with static or automatic storage
  // duration, or a subobject of one, which is undefined ([basic.life]/12).
  // S62: the stop, or in the constant mode the bullet, of a placement argument that placeAt cannot take (placeNope).
  bool placeNope(const char* what) {
    if (cq) return notConst(NotConst::PlacementNew);
    char m[400];
    snprintf(m, sizeof m, "a placement new-expression whose placement argument %s is not in the reference yet", what);
    return stop("not in the reference yet", m);
  }
  // S67 (placeFirst in Machine.lean): the placement argument `p` points to the start of storage an allocation function call
  // returned that holds no object: the new object of type `ty`, the first there, created when it fits (its size at most the
  // size requested, its alignment at most the storage's), its cells indeterminate; `made` false where `p` points elsewhere.
  bool placeFirst(const Ptr& p, TypeId ty, Loc& out, bool& made) {
    made = false;
    if (p.kind != PK::Whole || p.past || p.pathN != 0 || p.alloc >= allocs.n) return true;
    Alloc& a = allocs[p.alloc];
    if (!a.call || !a.noObj || !a.live) return true;
    u64 size = sizeOf(ty), align = alignOf(ty);
    char m[300];
    if (size > a.callN) {
      snprintf(m, sizeof m, "points to storage an allocation function returned for %llu bytes, too small for the object created (%llu bytes)",
               static_cast<unsigned long long>(a.callN), static_cast<unsigned long long>(size));
      return placeNope(m);
    }
    if (align > a.storageAlign()) {
      snprintf(m, sizeof m, "points to storage an allocation function returned aligned to %llu bytes, less than the alignment of the object created (%llu)",
               static_cast<unsigned long long>(a.storageAlign()), static_cast<unsigned long long>(align));
      return placeNope(m);
    }
    Vec<TypeId> tys;
    L.cellTypes(types, ty, tys);
    Alloc& b = allocs[p.alloc];
    b.ty = ty;
    b.cellFrom = cells.n;
    b.cellN = tys.n;
    for (u32 i = 0; i < tys.n; i++) cells.push(Cell{false, Val(), true});
    free(tys.p);
    L.cellBits(types, ty, 0, cellW, cellLoc);
    b.noObj = false;
    b.states = b.ended = b.vacant = NONE;
    b.isConst = b.constNew = false;
    out = Loc{p.alloc, {}, 0};
    made = true;
    return true;
  }
  // implicitPlaceArg in Machine.lean (S68): a placement argument pointing to the start of storage holding an array implicit
  // object creation created, for an object of its element type: its first element ([intro.object]/2).
  Ptr implicitPlaceArg(const Ptr& p, TypeId ty) {
    if (p.kind != PK::Whole || p.past || p.pathN != 0 || p.alloc >= allocs.n) return p;
    Alloc& a = allocs[p.alloc];
    if (!a.implicit || !a.live || types[a.ty].kind != TyKind::Array) return p;
    if (unqual(types[a.ty].inner) != unqual(ty)) return p;
    a.placedFirst = true;   // S71: its first element the new object (Alloc::placedFirst)
    Ptr q = p;
    q.kind = PK::Elem;
    q.idx = 0;
    q.bound = types[a.ty].bound;
    return q;
  }
  // reuseAnew in Machine.lean (S68): the placement argument points to the start of storage an allocation function call
  // returned whose object there, of another type, a placement new-expression created and whose lifetime ended: the new
  // object, the first anew when it fits, an allocation of its own (Alloc::reuses), the old one's lifetime over
  // (Alloc::reusedBy); `made` false for every other argument.
  bool reuseAnew(const Ptr& p, TypeId ty, Loc& out, bool& made) {
    made = false;
    if (p.kind != PK::Whole || p.past || p.pathN != 0 || p.alloc >= allocs.n) return true;
    const Alloc& a = allocs[p.alloc];
    if (!a.call || !a.live || a.noObj || a.implicit || !endedAlong(Loc{p.alloc, {}, 0}) || a.regions != NONE || a.reused != NONE ||
        a.around != NONE)
      return true;
    if (unqual(a.ty) == unqual(ty)) return true;
    u64 size = sizeOf(ty), align = alignOf(ty);
    char m[300];
    if (size > a.callN) {
      snprintf(m, sizeof m, "points to storage an allocation function returned for %llu bytes, too small for the object created (%llu bytes)",
               static_cast<unsigned long long>(a.callN), static_cast<unsigned long long>(size));
      return placeNope(m);
    }
    if (align > a.storageAlign()) {
      snprintf(m, sizeof m, "points to storage an allocation function returned aligned to %llu bytes, less than the alignment of the object created (%llu)",
               static_cast<unsigned long long>(a.storageAlign()), static_cast<unsigned long long>(align));
      return placeNope(m);
    }
    Alloc b = a;
    Vec<TypeId> tys;
    L.cellTypes(types, ty, tys);
    b.ty = ty;
    b.cellFrom = cells.n;
    b.cellN = tys.n;
    for (u32 i = 0; i < tys.n; i++) cells.push(Cell{false, Val(), true});
    free(tys.p);
    L.cellBits(types, ty, 0, cellW, cellLoc);
    b.noObj = false;
    b.implicit = false;
    b.states = b.ended = b.vacant = NONE;
    b.isConst = b.constNew = false;
    b.reuses = p.alloc;
    b.reusedBy = NONE;
    u32 bi = allocs.n;
    allocs.push(b);
    killAlloc(p.alloc);
    allocs[p.alloc].reusedBy = bi;
    out = Loc{bi, {}, 0};
    made = true;
    return true;
  }
  // S67 (emptyAgain): the first object in such storage, its initialization ended by an exception: the storage holds no object.
  void emptyAgain(u32 a) {
    Alloc& b = allocs[a];
    b.ty = types.basic(Basic::Void);
    b.cellN = 0;
    b.noObj = true;
    b.states = b.ended = b.vacant = NONE;
    b.isConst = b.constNew = false;
  }
  bool placeTarget(const Ptr& p, TypeId ty, Loc& out) {
    Loc l;
    l.alloc = p.alloc;
    l.pathN = p.pathN;
    for (u32 i = 0; i < p.pathN; i++) l.path[i] = p.path[i];
    if (p.kind == PK::Elem) {
      if (p.idx >= p.bound) return placeNope("points past the end of an object");
      if (l.pathN >= kMaxPath) return stop("limit", "objects nested too deeply");
      l.path[l.pathN++] = p.idx;
    } else if (p.kind == PK::Whole) {
      if (p.past) return placeNope("points past the end of an object");
    } else {
      return internal("a null placement argument");
    }
    // S68: in storage whose objects implicit object creation created, an object of another type in an object's storage
    return placeAt(l, ty, false,
                   allocs[p.alloc].implicit ? "points into storage an allocation function returned, to an object of another type than the allocated type that implicit object creation created there (an object of another type in an object's storage)"
                                            : "points to an object of another type than the allocated type", out);
  }
  // S66 (placeArrayTarget in Machine.lean): the array object an array placement new-expression whose allocation function is
  // operator new[](std::size_t, void*) creates its array object of type `ty` ("array of n T") in place of: the placement
  // argument points to the first element of an array object of that type (ignoring cv; [basic.life]/9, [expr.const.core]/2),
  // or to that array object itself, with placeAt's checks on it; any other placement argument a stop naming its case (the
  // bullet in the constant mode).
  bool placeArrayTarget(const Ptr& p, TypeId ty, Loc& out) {
    Loc l;
    l.alloc = p.alloc;
    l.pathN = p.pathN;
    for (u32 i = 0; i < p.pathN; i++) l.path[i] = p.path[i];
    if (p.kind == PK::Elem) {
      if (p.idx != 0) return placeNope(p.idx < p.bound ? "points to an element of an array other than its first" : "points past the end of an object");
    } else if (p.kind == PK::Whole) {
      if (p.past) return placeNope("points past the end of an object");
    } else {
      return internal("a null placement argument");
    }
    return placeAt(l, ty, true, "does not point to the first element of an array object of the array new-expression's allocated type (an object of another type in an object's storage)", out);
  }
  // S66: two types equal but for the const of arrays' elements, at every level (unqualElem in Elab.lean).
  bool sameUnqualElem(TypeId x, TypeId y) const {
    if (x == y) return true;
    const Type& X = types[x];
    const Type& Y = types[y];
    if (X.kind != TyKind::Array || Y.kind != TyKind::Array || X.bound != Y.bound) return false;
    return sameUnqualElem(X.inner, Y.inner);
  }
  // S62, S66 (placeAt): placeTarget's checks on the object at `l`, of the allocated type `ty` (ignoring cv: exactly, or for an
  // array type `arr` by sameUnqualElem), `other` naming the case where it is not.
  bool placeAt(Loc l, TypeId ty, bool arr, const char* other, Loc& out, bool anyTy = false) {
    auto nope = [&](const char* what) { return placeNope(what); };
    if (l.alloc >= allocs.n) return internal("bad allocation");
    // [basic.compound]/6: storage whose duration has ended
    if (!allocs[l.alloc].live) return nope("points to storage whose duration has ended");
    // [expr.const.core]/2: storage whose duration did not begin within the evaluation
    if (cq && (outsideOf(l.alloc) || isUnspec(l.alloc))) return notConst(NotConst::PlacementNew);
    if (L.anyVirtual) {
      u32 cp[kMaxPath], cn;
      if (!L.canon(types, allocs[l.alloc].ty, l.path, l.pathN, cp, cn, kMaxPath)) return stop("limit", "objects nested too deeply");
      for (u32 i = 0; i < cn; i++) l.path[i] = cp[i];
      l.pathN = cn;
    }
    const Alloc& a = allocs[l.alloc];
    // [basic.life]/12: within the storage a const complete object with static, thread or automatic storage duration occupies
    if (a.isConst && !a.constNew) {
      if (cq) return notConst(NotConst::PlacementNew);
      return ub("[basic.life]/12", "an object created within the storage that a const complete object with static or automatic storage duration occupies");
    }
    // [basic.life]/9: a const complete object a placement new-expression created is not transparently replaceable
    if (a.isConst) return nope("points into a const object that a placement new-expression created");
    // [intro.object]/2: a base class subobject is potentially-overlapping ([intro.object]/7)
    if (l.pathN > 0 && baseStep(l, l.pathN - 1)) return nope("points to a base class subobject, a potentially-overlapping subobject");
    TypeId at = typeAt(a.ty, l.path, l.pathN);
    if (!anyTy && (arr ? !sameUnqualElem(at, ty) : at != ty)) return nope(other);
    if (l.pathN > 0) {
      // [intro.object]/2: "the lifetime of e's containing object has begun and not ended"
      Loc pre = l;
      pre.pathN--;
      bool within = !endedAlong(pre);
      for (u32 j = 0; within && j + 1 < l.pathN; j++) {
        if (!unionAt(l, j)) continue;
        const Cell& c = cells[a.cellFrom + cellIndex(a.ty, l.path, j)];
        within = c.init && c.v.i == l.path[j];
      }
      CState st;
      if (within && stateOf(pre, st)) within = st == CState::Constructed;
      if (!within) return nope("points to a subobject of an object outside its lifetime");
    }
    CState st;
    if (stateOf(l, st) && (st == CState::Started || st == CState::BasesConstructed || st == CState::StartedDestructing || st == CState::DestructingBases))
      return nope("points to an object under construction or destruction");
    out = l;
    return true;
  }
  // killOne in Machine.lean: the storage of allocation `a` ends; S69: with it its region allocations' (Alloc::regions).
  void killAlloc(u32 a) {
    allocs[a].live = false;
    for (u32 i = allocs[a].regions; i != NONE; i = regionLinks[i].next) allocs[regionLinks[i].alloc].live = false;
    // S71: the array the object at the start is the first element of (Alloc::around)
    if (allocs[a].around != NONE) allocs[allocs[a].around].live = false;
  }
  // S69 (Machine.lean's S69 section; MODEL.md 9.1's S69 [D]): placement new-expressions reusing a region of an object's storage
  // for an object of another type or at an offset.
  // Entries of a list of `endedEntries` from `head` exactly at `path` (prefix: at or above it).
  bool listHas(u32 head, const u32* path, u32 n, bool prefix) const {
    for (u32 i = head; i != NONE; i = endedEntries[i].next) {
      const StateEntry& e = endedEntries[i];
      if (prefix ? e.pathN > n : e.pathN != n) continue;
      bool same = true;
      for (u32 j = 0; j < e.pathN && same; j++) same = statePaths[e.pathFrom + j] == path[j];
      if (same) return true;
    }
    return false;
  }
  void listAdd(u32* head, const u32* path, u32 n) {
    if (listHas(*head, path, n, false)) return;
    StateEntry e{*head, statePaths.n, n, CState::Destructed};
    for (u32 j = 0; j < n; j++) statePaths.push(path[j]);
    endedEntries.push(e);
    *head = endedEntries.n - 1;
  }
  // endedCase: 0 no entry of Alloc::ended at or above `l`; 1 the object or one it is within ended; 2 only objects it is within
  // whose storage was partly reused (Alloc::partly), its own storage not reused.
  int endedCase(const Loc& l) const {
    bool any = false, hard = false;
    for (u32 i = allocs[l.alloc].ended; i != NONE; i = endedEntries[i].next) {
      const StateEntry& e = endedEntries[i];
      if (e.pathN > l.pathN) continue;
      bool same = true;
      for (u32 j = 0; j < e.pathN && same; j++) same = statePaths[e.pathFrom + j] == l.path[j];
      if (!same) continue;
      any = true;
      if (e.pathN == l.pathN || !listHas(allocs[l.alloc].partly, l.path, e.pathN, false)) hard = true;
    }
    return !any ? 0 : hard ? 1 : 2;
  }
  bool partlyStop() {
    return stop("not in the reference yet", "an access to, or a member function call for, a subobject whose storage was not reused, of an object whose lifetime ended because a placement new-expression reused part of its storage for an object not nested within it, which may or may not be within its lifetime ([basic.life]/2, [intro.object]/2), is not in the reference yet");
  }
  // regionBase: the storage root of allocation `a` and the offset of its storage in it.
  void regionBase(u32 a, u32& r, u64& off) const {
    if (allocs[a].region != NONE) {
      r = allocs[a].region;
      off = allocs[a].regionOff;
    } else {
      r = a;
      off = 0;
    }
  }
  u64 storageSize(const Alloc& a) const { return a.call ? a.callN : sizeOf(a.ty); }
  // alignCase in Machine.lean (S69; S70 a function of its own): [basic.align]/1 for an object of alignment `algn` at offset
  // `s` of storage whose start the policy aligns to `base` bytes: 0 aligned, 1 misaligned whatever the address, 2 depending on it.
  static int alignCase(u64 base, u64 algn, u64 s) {
    u64 g = base < algn ? base : algn;
    if (g != 0 && s % g != 0) return 1;
    if (algn > base) return 2;
    return 0;
  }
  u64 storageBaseAlign(const Alloc& a) const {
    if (a.call || (a.dynamic && !a.arrayNew)) return a.storageAlign();
    // S75: an array new-expression's array object: the allocation function's result plus the policy's array allocation
    // overhead (Alloc::cookie), aligned to the greatest power of two dividing both (storageBaseAlign in Machine.lean)
    if (a.dynamic && a.arrayNew) {
      u64 x = a.storageAlign(), y = a.cookie;
      if (y == 0) return x;
      while (y != 0) { u64 t = x % y; x = y; y = t; }
      return x;
    }
    // S77: a variable with alignment-specifiers, aligned to the alignment they give (Alloc::declAlign) if stricter
    u64 al = alignOf(a.ty);
    return a.declAlign > al ? a.declAlign : al;
  }
  // S75 (callUCharArray in Machine.lean): storage an allocation function call returned whose object is the array of unsigned
  // char a placement new-expression created at its start, with no implicit object creation's choice and no S68 reuse.
  bool callUCharArray(const Alloc& bl) {
    if (!bl.call || bl.noObj || bl.implicit || bl.reuses != NONE || bl.reusedBy != NONE) return false;
    TypeId t = unqual(bl.ty);
    return types[t].kind == TyKind::Array && types.isBasic(unqual(types[t].inner), Basic::UChar);
  }
  struct RegionObj {
    u32 path[kMaxPath];
    u32 pathN;
    u64 off, size;
    TypeId ty;
    bool partly;
  };
  // S74 (Part, partSize, classKids, unionKid in Machine.lean): how the storage walks reach a subobject: a complete object, a member
  // subobject or an array element (Obj, its type's size); a base class subobject (Base, its class's non-virtual size, Itanium's
  // nvsize, dsize; zero for an empty class, [intro.object]/8; its virtual base classes in the most derived object only); a bit-field
  // of width `w` from bit `sh` of the byte at its offset (Bits; [intro.memory]/3, no address of its own, [class.bit]/3).
  enum class PartK : u8 { Obj, Base, Bits };
  struct WalkPart {
    PartK k = PartK::Obj;
    u32 sh = 0, w = 0;
  };
  u64 partSize(const WalkPart& part, TypeId ty) const {
    if (part.k == PartK::Bits) return (part.sh + part.w + 7) / 8;
    if (part.k == PartK::Base && types[ty].kind == TyKind::Class) {
      const ClassLayout* c = L.cls(types[ty].cls);
      if (!c) return 0;
      return c->empty ? 0 : c->dsize;
    }
    return sizeOf(ty);
  }
  struct Kid {
    u32 k;
    TypeId ty;
    u64 off;
    WalkPart part;
  };
  // classKids: the subobjects of an object of class `c` at offset `off` (`nv`: a base class subobject, its non-virtual part): its
  // base class subobjects but the places of its virtual base classes, its members (a bit-field as Bits), and, as a most derived
  // object, its virtual base class subobjects at index membersN + j (Layouts::canon) and their offsets.
  void classKids(const ClassLayout& c, bool nv, u64 off, Vec<Kid>& out) {
    for (u32 k = 0; k < c.membersN; k++) {
      if (c.isVirtualSlot(k)) continue;
      Kid d{k, L.member(c, k), off + L.offsets[c.membersFrom + k], WalkPart{}};
      if (k < c.nbases) d.part.k = PartK::Base;
      else if (L.width(c, k) != 0) d.part = WalkPart{PartK::Bits, L.shift(c, k), L.width(c, k)};
      out.push(d);
    }
    if (nv) return;
    for (u32 j = 0; j < c.vbasesN; j++) {
      Kid d{c.membersN + j, types.classT(L.vbase(c, j)), off + L.vbaseOffs[c.vbasesFrom + j], WalkPart{PartK::Base, 0, 0}};
      out.push(d);
    }
  }
  // S81 (padKnown in Machine.lean): whether the machine knows the padding state of `a`'s storage: no object in it ended its
  // lifetime (Alloc::ended and the lists among it), or S68's, S70's and S71's allocations standing for storage of others (a storage
  // root's region allocations leave it known, as in Machine.lean). S84: a region allocation has a padding state of its own, by its
  // own offsets, not known when made (Alloc::pad opaque) and known per range where the machine sets it (before S84 never known).
  bool padKnown(const Alloc& a) const {
    return a.ended == NONE && a.vacant == NONE && a.reused == NONE && a.partly == NONE && a.unbegun == NONE &&
           a.reuses == NONE && a.reusedBy == NONE && !a.view && a.around == NONE && a.aroundOf == NONE;
  }
  // S81 (padAt): the padding state of byte x of `a`'s storage.
  repr::Pad padAt(const Alloc& a, u64 x) const {
    if (!padKnown(a)) return repr::Pad::Opaque;
    for (u32 i = a.pads; i != NONE; i = padEntries[i].next)
      if (padEntries[i].lo <= x && x < padEntries[i].hi) return padEntries[i].p;
    return a.pad;
  }
  // S84 (familyPadAt in Machine.lean): the padding state of byte x (of the storage root's storage) of the root `r` whose family is
  // `fam`, from the allocation of the family that holds it: the newest region allocation holding the byte whose padding state is
  // known, by its own offsets; else the root's.
  repr::Pad familyPadAt(const Alloc& r, const Vec<u32>& fam, u64 x) const {
    u32 best = NONE;
    for (u32 i = 0; i < fam.n; i++) {
      const Alloc& b = allocs[fam[i]];
      if (b.region == NONE || !b.live || !padKnown(b)) continue;
      if (b.regionOff <= x && x < b.regionOff + sizeOf(b.ty) && (best == NONE || fam[i] > best)) best = fam[i];
    }
    if (best != NONE) return padAt(allocs[best], x - allocs[best].regionOff);
    return padAt(r, x);
  }
  // S81 (subRange): the bytes [lo, hi) of the subobject at `l` of its allocation's storage, a base class subobject's its class's
  // non-virtual size.
  void subRange(const Loc& l, u64& lo, u64& hi) const {
    const Alloc& a = allocs[l.alloc];
    lo = L.offsetOf(t, types, a.ty, l.path, l.pathN);
    WalkPart p;
    if (l.pathN > 0 && baseStep(l, l.pathN - 1)) p.k = PartK::Base;
    hi = lo + partSize(p, typeAt(a.ty, l.path, l.pathN));
  }
  // S88 (unionRanges in Machine.lean): the bytes [lo, hi) from the first byte of an object of type `ty` at byte `off` of each union
  // subobject of it not within another union subobject (the union itself where `ty` is one), through arrays' elements, base class
  // subobjects and members, a bit-field none (`p` unused).
  void unionRangesOf(TypeId ty, u64 off, Vec<ObjPad>& out, u32 fuel) {
    if (fuel == 0) return;
    const Type& tt = types[ty];
    if (tt.kind == TyKind::Array) {
      u64 es = sizeOf(tt.inner);
      for (u32 k = 0; k < tt.bound; k++) unionRangesOf(tt.inner, off + k * es, out, fuel - 1);
      return;
    }
    if (tt.kind != TyKind::Class) return;
    const ClassLayout* c = L.cls(tt.cls);
    if (!c) return;
    if (c->isUnion) {
      out.push(ObjPad{off, off + sizeOf(ty), repr::Pad::Opaque});
      return;
    }
    Vec<Kid> kids;
    classKids(*c, false, off, kids);
    for (u32 i = 0; i < kids.n; i++)
      if (kids[i].part.k != PartK::Bits) unionRangesOf(kids[i].ty, kids[i].off, out, fuel - 1);
    free(kids.p);
  }
  // S88 (unionPads in Machine.lean): the padding states `v`, a class value read from the object of type `ty` at byte `lo` of
  // allocation `x`, carries: over the bytes of each of its outermost union subobjects each byte's padAt, coalesced within each
  // union; none (`pads` false) beyond 65536 such bytes.
  void unionPadsOf(u32 x, TypeId ty, u64 lo, Val& v) {
    Vec<ObjPad> us;
    unionRangesOf(ty, 0, us, 1000);
    u64 tot = 0;
    for (u32 i = 0; i < us.n; i++) tot += us[i].hi - us[i].lo;
    v.padFrom = objPads.n;
    v.padN = 0;
    v.pads = tot <= 65536;
    if (v.pads)
      for (u32 i = 0; i < us.n; i++) {
        u32 first = objPads.n;
        for (u64 b = us[i].lo; b < us[i].hi; b++) {
          repr::Pad p = padAt(allocs[x], lo + b);
          if (objPads.n > first && objPads[objPads.n - 1].hi == b && objPads[objPads.n - 1].p == p) objPads[objPads.n - 1].hi = b + 1;
          else objPads.push(ObjPad{b, b + 1, p});
        }
      }
    v.padN = objPads.n - v.padFrom;
    free(us.p);
  }
  // S81 (setPads): the padding state of [lo, hi) of allocation `x` becomes `p`.
  void setPads(u32 x, u64 lo, u64 hi, repr::Pad p) {
    if (hi <= lo) return;
    padEntries.push(PadEntry{lo, hi, p, allocs[x].pads});
    allocs[x].pads = padEntries.n - 1;
  }
  // S81 (padAllZero, padMaybeZero): a zero step of the machine that may or may not be a zero-initialization: zero padding stays
  // zero, any other becomes not known. S87: the union steps are gone from it (trickPad's union case, setActive's `init`,
  // endActive's `fold` keep the padding state), so it remains only for a folded form's padding bits where the constant mode does
  // not give them (TK::Padding unset with `op` 0, padMark).
  bool padAllZero(const Alloc& a, u64 lo, u64 hi) const {
    if (hi - lo <= 65536) {
      for (u64 x = lo; x < hi; x++)
        if (padAt(a, x) != repr::Pad::Zero) return false;
      return true;
    }
    if (!padKnown(a) || a.pad != repr::Pad::Zero) return false;
    for (u32 i = a.pads; i != NONE; i = padEntries[i].next)
      if (padEntries[i].p != repr::Pad::Zero && !(padEntries[i].hi <= lo || hi <= padEntries[i].lo)) return false;
    return true;
  }
  void padMaybeZero(u32 x, u64 lo, u64 hi) {
    if (padAllZero(allocs[x], lo, hi)) return;
    setPads(x, lo, hi, repr::Pad::Opaque);
  }
  void padMaybeZero(const Loc& l) {
    u64 lo, hi;
    subRange(l, lo, hi);
    padMaybeZero(l.alloc, lo, hi);
  }
  // S83 (padMark): the mark TK::Padding `x` of the padding bits of the object at `l`: set, a zero-initialization the draft
  // performs, zero; unset, a folded form's, padMaybeZero's; S85: unset with `op` 1, a folded form's last step, the states of
  // its ranges by their offsets from the object, each clipped to it (setFoldPads).
  void padMark(const Loc& l, const TExpr& x) {
    u64 lo, hi;
    subRange(l, lo, hi);
    if (x.flag) setPads(l.alloc, lo, hi, repr::Pad::Zero);
    else if (x.op == 1) {
      for (u32 i = 0; i < x.argsN; i++) {
        const PadRange& r = prog.padRanges[x.argsFrom + i];
        setPads(l.alloc, lo + r.lo, hi < lo + r.hi ? hi : lo + r.hi, repr::Pad{static_cast<repr::PadK>(r.k), r.v});
      }
    } else padMaybeZero(l.alloc, lo, hi);
  }
  // overlapObjs: the objects within their lifetime of allocation `x` overlapping the bytes [s, e) of its root's storage, from the
  // object at `l` of type `ty` at offset `off`, reached as `part` says (S74); `outside`: a subobject within its lifetime of it lies
  // outside them, a base class subobject of zero size too (it occupies no byte, so no reuse ends it, MODEL.md 9.1's S74 [I]); `why`
  // names what the walk does not model (false).
  bool overlapObjs(u32 x, u64 s, u64 e, Loc& l, TypeId ty, u64 off, WalkPart part, Vec<RegionObj>& out, bool& outside, const char*& why,
                   u32 fuel) {
    outside = false;
    if (fuel == 0) {
      why = "objects nested too deeply";
      return false;
    }
    u64 sz = partSize(part, ty);
    if (endedAlong(l)) return true;
    if (part.k == PartK::Base && sz == 0) {
      outside = true;
      return true;
    }
    if (off + sz <= s || e <= off) {
      outside = true;
      return true;
    }
    u32 me = out.n;
    RegionObj o;
    o.pathN = l.pathN;
    for (u32 j = 0; j < l.pathN; j++) o.path[j] = l.path[j];
    o.off = off;
    o.size = sz;
    o.ty = ty;
    o.partly = false;
    out.push(o);
    bool any = false;
    const Type& T = types[ty];
    auto kid = [&](u32 k, TypeId kt, u64 ko, WalkPart kp) {
      if (l.pathN >= kMaxPath) {
        why = "objects nested too deeply";
        return false;
      }
      l.path[l.pathN++] = k;
      bool ko2 = false;
      bool ok = overlapObjs(x, s, e, l, kt, ko, kp, out, ko2, why, fuel - 1);
      l.pathN--;
      if (ko2) any = true;
      return ok;
    };
    if (T.kind == TyKind::Array) {
      u64 es = sizeOf(T.inner);
      if (es != 0) {
        u64 lo = s > off ? (s - off) / es : 0;
        u64 hi = (e - off + es - 1) / es;
        if (hi > T.bound) hi = T.bound;
        for (u64 i = lo; i < hi; i++)
          if (!kid(static_cast<u32>(i), T.inner, off + i * es, WalkPart{})) return false;
        u64 outsideN = T.bound - (hi - lo);
        // the elements outside the region are within their lifetime unless each has an entry of its own
        u64 endedOut = 0;
        Vec<u32> seen;
        for (u32 i = allocs[x].ended; i != NONE; i = endedEntries[i].next) {
          const StateEntry& en = endedEntries[i];
          if (en.pathN != l.pathN + 1) continue;
          bool same = true;
          for (u32 j = 0; j < l.pathN && same; j++) same = statePaths[en.pathFrom + j] == l.path[j];
          if (!same) continue;
          u32 k = statePaths[en.pathFrom + l.pathN];
          if (k >= lo && k < hi) continue;
          bool dup = false;
          for (u32 j = 0; j < seen.n && !dup; j++) dup = seen[j] == k;
          if (!dup) {
            seen.push(k);
            endedOut++;
          }
        }
        free(seen.p);
        if (outsideN > endedOut) any = true;
      }
    } else if (T.kind == TyKind::Class) {
      const ClassLayout* c = L.cls(T.cls);
      if (!c) {
        why = "an object of an incomplete class";
        return false;
      }
      if (c->isUnion) {
        const Cell& rc = cells[allocs[x].cellFrom + cellIndex(allocs[x].ty, l.path, l.pathN)];
        if (rc.init && rc.v.i < c->membersN) {
          u32 k = static_cast<u32>(rc.v.i);
          WalkPart kp;
          if (L.width(*c, k) != 0) kp = WalkPart{PartK::Bits, L.shift(*c, k), L.width(*c, k)};
          if (!kid(k, L.member(*c, k), off + L.offsets[c->membersFrom + k], kp)) return false;
        }
      } else {
        Vec<Kid> ks;
        classKids(*c, part.k == PartK::Base, off, ks);
        bool ok = true;
        for (u32 i = 0; i < ks.n && ok; i++) ok = kid(ks[i].k, ks[i].ty, ks[i].off, ks[i].part);
        free(ks.p);
        if (!ok) return false;
      }
    }
    out[me].partly = any;
    outside = any;
    return true;
  }
  // exactObjs: the paths of the objects of allocation `x`, within their lifetime or not, whose storage is exactly [s, e), of the
  // type `ty` (`arr`: by sameUnqualElem), from the object at `l` of type `at` at offset `off`, reached as `part` says (S74): never a
  // base class subobject (potentially-overlapping, [intro.object]/2, /7) nor a bit-field (no address, [class.bit]/3).
  bool exactObjs(u64 s, u64 e, TypeId ty, bool arr, Loc& l, TypeId at, u64 off, WalkPart part, Vec<RegionObj>& out, const char*& why,
                 u32 fuel) {
    if (fuel == 0) {
      why = "objects nested too deeply";
      return false;
    }
    u64 sz = partSize(part, at);
    if (!(off <= s && e <= off + sz)) return true;
    if (part.k == PartK::Obj && off == s && sz == e - s && (arr ? sameUnqualElem(at, ty) : unqual(at) == unqual(ty))) {
      RegionObj o;
      o.pathN = l.pathN;
      for (u32 j = 0; j < l.pathN; j++) o.path[j] = l.path[j];
      o.off = off;
      o.size = sz;
      o.ty = at;
      o.partly = false;
      out.push(o);
    }
    const Type& T = types[at];
    auto kid = [&](u32 k, TypeId kt, u64 ko, WalkPart kp) {
      if (l.pathN >= kMaxPath) {
        why = "objects nested too deeply";
        return false;
      }
      l.path[l.pathN++] = k;
      bool ok = exactObjs(s, e, ty, arr, l, kt, ko, kp, out, why, fuel - 1);
      l.pathN--;
      return ok;
    };
    if (T.kind == TyKind::Array) {
      u64 es = sizeOf(T.inner);
      if (es != 0) {
        u64 i = (s - off) / es;
        if (i < T.bound && !kid(static_cast<u32>(i), T.inner, off + i * es, WalkPart{})) return false;
      }
    } else if (T.kind == TyKind::Class) {
      const ClassLayout* c = L.cls(T.cls);
      if (!c) {
        why = "an object of an incomplete class";
        return false;
      }
      Vec<Kid> ks;
      classKids(*c, part.k == PartK::Base, off, ks);
      bool ok = true;
      for (u32 i = 0; i < ks.n && ok; i++) ok = kid(ks[i].k, ks[i].ty, ks[i].off, ks[i].part);
      free(ks.p);
      if (!ok) return false;
    }
    return true;
  }
  // rootFamily: `r` and its live region allocations.
  void rootFamily(u32 r, Vec<u32>& fam) const {
    fam.push(r);
    Vec<u32> rs;
    for (u32 i = allocs[r].regions; i != NONE; i = regionLinks[i].next) rs.push(regionLinks[i].alloc);
    // newest first, as Alloc.regions in Machine.lean
    // S70: not a non-allocating call's region allocation that holds no object (Alloc::view)
    for (u32 i = 0; i < rs.n; i++)
      if (allocs[rs[i]].live && !allocs[rs[i]].view) fam.push(rs[i]);
    free(rs.p);
    // S73: the array an allocation function call's object of class type is the first element of (Alloc::around), whose storage is
    // the call's (familyPaths leaves its own first element out)
    if (allocs[r].around != NONE) fam.push(allocs[r].around);
  }
  // placeBase in Machine.lean (S73): the storage root and offset for a placement new-expression in allocation `a`: the array an
  // allocation function call's object of class type is the first element of is at the start of that call's storage.
  void placeBase(u32 a, u32& r, u64& off) const {
    if (allocs[a].aroundOf != NONE) {
      r = allocs[a].aroundOf;
      off = 0;
    } else {
      regionBase(a, r, off);
    }
  }
  // familyPaths in Machine.lean (S73): the objects from `from` on an object walk found in allocation `x`, without those within the
  // first element of the array an allocation function call's object is the first element of (that object, the call's own).
  void familyPaths(u32 x, Vec<RegionObj>& os, u32 from) const {
    if (allocs[x].aroundOf == NONE) return;
    u32 k = from;
    for (u32 i = from; i < os.n; i++)
      if (!(os[i].pathN > 0 && os[i].path[0] == 0)) os[k++] = os[i];
    os.n = k;
  }
  bool regionNope(const char* what) {
    char m[600];
    snprintf(m, sizeof m, "a placement new-expression creating an object in the storage of another object, where %s, is not in the reference yet", what);
    return stop("not in the reference yet", m);
  }
  // endOverlapping (Machine.lean): the objects of the allocations of root `r` overlapping [s, e) end their lifetimes but those the
  // new object is nested within (`keep`, and the arrays of unsigned char containing [ns, ne) with their containing objects).
  bool endOverlapping(u32 r, u64 s, u64 e, const Loc* keep, bool nest, u64 ns, u64 ne) {
    Vec<u32> fam;
    rootFamily(r, fam);
    struct Part { u32 x; u32 from, n; };
    Vec<RegionObj> all;
    Vec<Part> parts;
    bool ok = true;
    for (u32 i = 0; i < fam.n && ok; i++) {
      u32 x = fam[i];
      Loc l;
      l.alloc = x;
      l.pathN = 0;
      u64 base = allocs[x].region != NONE ? allocs[x].regionOff : 0;
      const char* why = "";
      bool outside;
      u32 from = all.n;
      if (!overlapObjs(x, s, e, l, allocs[x].ty, base, WalkPart{}, all, outside, why, 1000)) ok = regionNope(why);
      familyPaths(x, all, from);   // S73
      parts.push(Part{x, from, all.n - from});
    }
    auto prefix = [](const u32* a, u32 an, const u32* b, u32 bn) {
      if (an > bn) return false;
      for (u32 j = 0; j < an; j++)
        if (a[j] != b[j]) return false;
      return true;
    };
    auto isUCharArr = [&](TypeId t) {
      const Type& T = types[t];
      return T.kind == TyKind::Array && types.isBasic(T.inner, Basic::UChar);
    };
    auto survives = [&](u32 x, const RegionObj& o) {
      if (keep && keep->alloc == x && (prefix(o.path, o.pathN, keep->path, keep->pathN) || prefix(keep->path, keep->pathN, o.path, o.pathN)))
        return true;
      if (!nest) return false;
      for (u32 pi = 0; pi < parts.n; pi++) {
        if (parts[pi].x != x) continue;
        if (keep && keep->alloc == x) continue;
        for (u32 j = parts[pi].from; j < parts[pi].from + parts[pi].n; j++) {
          const RegionObj& p = all[j];
          if (isUCharArr(p.ty) && p.off <= ns && ne <= p.off + p.size && prefix(o.path, o.pathN, p.path, p.pathN)) return true;
        }
      }
      return false;
    };
    for (u32 pi = 0; pi < parts.n && ok; pi++) {
      u32 x = parts[pi].x;
      for (u32 j = parts[pi].from; j < parts[pi].from + parts[pi].n && ok; j++) {
        const RegionObj& o = all[j];
        if (survives(x, o)) continue;
        Loc l;
        l.alloc = x;
        l.pathN = o.pathN;
        for (u32 k = 0; k < o.pathN; k++) l.path[k] = o.path[k];
        CState st;
        if (stateOf(l, st) && underway(st)) ok = regionNope("an object under construction or destruction occupies part of that storage");
      }
      for (u32 j = parts[pi].from; j < parts[pi].from + parts[pi].n && ok; j++) {
        const RegionObj& o = all[j];
        if (survives(x, o)) continue;
        listAdd(&allocs[x].ended, o.path, o.pathN);
        listAdd(&allocs[x].reused, o.path, o.pathN);
        if (o.partly) listAdd(&allocs[x].partly, o.path, o.pathN);
      }
    }
    free(fam.p);
    free(all.p);
    free(parts.p);
    return ok;
  }
  // regionWanted (Machine.lean): whether the placement new-expression creates its object in a region of an object's storage.
  bool regionWanted(const Ptr& p, TypeId ty, bool arr) {
    if (cq || p.kind == PK::Null || p.alloc >= allocs.n) return false;
    const Alloc& a = allocs[p.alloc];
    if (!a.live || a.noObj || a.reuses != NONE || a.reusedBy != NONE || a.isConst) return false;
    Loc l;
    l.alloc = p.alloc;
    l.pathN = p.pathN;
    for (u32 i = 0; i < p.pathN; i++) l.path[i] = p.path[i];
    if (p.kind == PK::Elem) {
      if (p.idx >= p.bound) return true;
      if (arr && p.idx != 0) return true;
      if (!arr) {
        if (l.pathN >= kMaxPath) return false;
        l.path[l.pathN++] = p.idx;
      }
    } else if (p.past) {
      return true;
    }
    if (L.anyVirtual) {
      u32 cp[kMaxPath], cn;
      if (!L.canon(types, a.ty, l.path, l.pathN, cp, cn, kMaxPath)) return false;
      for (u32 i = 0; i < cn; i++) l.path[i] = cp[i];
      l.pathN = cn;
    }
    // S74: a base class subobject is potentially-overlapping ([intro.object]/7): an object in a region of the derived object's
    // storage ([intro.object]/2, [basic.life]/9; before S74, S62's stop)
    if (l.pathN > 0 && baseStep(l, l.pathN - 1)) return true;
    TypeId here = typeAt(a.ty, l.path, l.pathN);
    if (!(arr ? sameUnqualElem(here, ty) : here == ty)) return true;
    if (l.pathN == 0) return false;
    return listHas(a.reused, l.path, l.pathN - 1, true);
  }
  // placeRegion (Machine.lean): the object of type `ty` the placement new-expression creates in a region of an object's storage.
  bool placeRegion(const Ptr& p, TypeId ty, bool arr, Loc& out) {
    u32 a = p.alloc;
    u32 r;
    u64 base;
    // S73: the array an allocation function call's object of class type is the first element of is in that call's storage
    // (placeBase; before S73 a stop, the root's family now holding it, rootFamily)
    placeBase(a, r, base);
    if (!allocs[r].live) return placeNope("points to storage whose duration has ended");
    if (allocs[r].reuses != NONE || allocs[r].reusedBy != NONE)
      return regionNope("the storage is that of an allocation function call a placement new-expression reused at its start (S68)");
    u64 s = base + ptrOffset(p);
    u64 sz = sizeOf(ty), algn = alignOf(ty);
    u64 e = s + sz;
    u64 total = storageSize(allocs[r]);
    char m[400];
    if (e > total) {
      snprintf(m, sizeof m, "the object (%llu bytes at offset %llu) extends beyond the storage of the complete object (%llu bytes)",
               static_cast<unsigned long long>(sz), static_cast<unsigned long long>(s), static_cast<unsigned long long>(total));
      return regionNope(m);
    }
    if (allocs[r].isConst && !allocs[r].constNew)
      return ub("[basic.life]/12", "an object created within the storage that a const complete object with static or automatic storage duration occupies");
    if (allocs[r].isConst) return regionNope("the storage is that of a const object a placement new-expression created");
    Vec<u32> fam;
    rootFamily(r, fam);
    bool ok = true;
    for (u32 i = 0; i < fam.n && ok; i++)
      if (allocs[fam[i]].isConst) ok = regionNope("part of the storage is that of a const object a placement new-expression created");
    // [intro.object]/2, [basic.life]/9: the objects of its type exactly at the region
    struct Cand { u32 x; RegionObj o; };
    Vec<Cand> cands;
    for (u32 i = 0; i < fam.n && ok; i++) {
      u32 x = fam[i];
      Vec<RegionObj> qs;
      Loc l;
      l.alloc = x;
      l.pathN = 0;
      const char* why = "";
      u64 xb = allocs[x].region != NONE ? allocs[x].regionOff : 0;
      if (!exactObjs(s, e, ty, arr, l, allocs[x].ty, xb, WalkPart{}, qs, why, 1000)) ok = regionNope(why);
      familyPaths(x, qs, 0);   // S73
      for (u32 j = 0; ok && j < qs.n; j++) {
        const RegionObj& q = qs[j];
        bool cand = q.pathN == 0;
        if (!cand) {
          Loc ql;
          ql.alloc = x;
          ql.pathN = q.pathN;
          for (u32 k = 0; k < q.pathN; k++) ql.path[k] = q.path[k];
          Loc pre = ql;
          pre.pathN--;
          bool within = !endedAlong(pre);
          const Alloc& xa = allocs[x];
          for (u32 k = 0; within && k + 1 < ql.pathN; k++) {
            if (!unionAt(ql, k)) continue;
            const Cell& c = cells[xa.cellFrom + cellIndex(xa.ty, ql.path, k)];
            within = c.init && c.v.i == ql.path[k];
          }
          CState st;
          if (within && stateOf(pre, st)) within = st == CState::Constructed;
          cand = within;
        }
        if (cand) {
          Cand c;
          c.x = x;
          c.o = q;
          cands.push(c);
        }
      }
      free(qs.p);
    }
    if (ok && cands.n == 1) {
      Loc l;
      l.alloc = cands[0].x;
      l.pathN = cands[0].o.pathN;
      for (u32 k = 0; k < l.pathN; k++) l.path[k] = cands[0].o.path[k];
      ok = placeAt(l, ty, arr, "", out, true);
      if (ok) {
        const Alloc& xa = allocs[out.alloc];
        bool nest = true;
        u64 ns = s, ne = e;
        if (out.pathN != 0) {
          if (xa.region != NONE) {
            ns = xa.regionOff;
            ne = xa.regionOff + sizeOf(xa.ty);
          } else {
            nest = false;
          }
        }
        ok = endOverlapping(r, s, e, &out, nest, ns, ne);
      }
    } else if (ok && cands.n > 1) {
      ok = regionNope("two objects of its type, whose storage is exactly the new object's, could each be the one it replaces");
    } else if (ok) {
      u64 g = storageBaseAlign(allocs[r]);
      if (algn < g) g = algn;
      if (g != 0 && s % g != 0) {
        snprintf(m, sizeof m, "an object created in storage that does not meet the alignment requirement of its type (%llu bytes): at offset %llu of storage aligned to %llu bytes",
                 static_cast<unsigned long long>(algn), static_cast<unsigned long long>(s), static_cast<unsigned long long>(storageBaseAlign(allocs[r])));
        ok = ub("[basic.align]/1", m);
      } else if (algn > storageBaseAlign(allocs[r])) {
        snprintf(m, sizeof m, "the address meets the alignment requirement of its type (%llu bytes) only if the complete object is placed at an address the policy does not guarantee (its storage aligned to %llu bytes)",
                 static_cast<unsigned long long>(algn), static_cast<unsigned long long>(storageBaseAlign(allocs[r])));
        ok = regionNope(m);
      } else {
        ok = endOverlapping(r, s, e, nullptr, true, s, e);
        if (ok) {
          u32 b = allocRaw(ty, false);
          for (u32 i = 0; i < allocs[b].cellN; i++) cells[allocs[b].cellFrom + i].indet = true;
          allocs[b].region = r;
          allocs[b].regionOff = s;
          regionLinks.push(RegionLink{b, allocs[r].regions});
          allocs[r].regions = regionLinks.n - 1;
          out = Loc{b, {}, 0};
        }
      }
    }
    free(fam.p);
    free(cands.p);
    return ok;
  }
  // endOthers (Machine.lean): after S62's or S66's reuse at `l`, the objects of the other allocations of its storage root.
  bool endOthers(const Loc& l, TypeId ty) {
    u32 r;
    u64 base;
    placeBase(l.alloc, r, base);   // S73
    if (allocs[r].regions == NONE) return true;
    const Alloc& a = allocs[l.alloc];
    u64 s = base + L.offsetOf(t, types, a.ty, l.path, l.pathN);
    u64 e = s + sizeOf(ty);
    bool nest = true;
    u64 ns = s, ne = e;
    if (a.region != NONE) {
      ns = a.regionOff;
      ne = a.regionOff + sizeOf(a.ty);
    } else if (l.pathN != 0) {
      nest = false;
    }
    return endOverlapping(r, s, e, &l, nest, ns, ne);
  }
  // S62 (reuseAt): [basic.life]/2: the storage of the object at `l`, of type `ty`, is reused by the object a placement
  // new-expression creates there: the lifetime of the object there ends (its destructor not run, /6), a member of a union
  // becomes its active member (setActive), the cells have indeterminate values until the initialization writes them, and the
  // construction states, ends of lifetimes and vacant places at or below it are gone.
  void reuseAt(const Loc& l, TypeId ty) {
    if (l.pathN > 0 && unionAt(l, l.pathN - 1)) setActive(l, l.pathN - 1, l.path[l.pathN - 1]);
    Alloc& a = allocs[l.alloc];
    u32 i = cellIndex(a.ty, l.path, l.pathN);
    u32 n = L.cellCount(types, ty);
    for (u32 j = 0; j < n; j++) cells[a.cellFrom + i + j] = Cell{false, Val(), true};
    dropAtOrBelow(&allocs[l.alloc].states, stateEntries, l);
    dropAtOrBelow(&allocs[l.alloc].ended, endedEntries, l);
    dropAtOrBelow(&allocs[l.alloc].vacant, endedEntries, l);
    dropAtOrBelow(&allocs[l.alloc].reused, endedEntries, l);   // S69
    dropAtOrBelow(&allocs[l.alloc].partly, endedEntries, l);
    dropAtOrBelow(&allocs[l.alloc].unbegun, endedEntries, l);   // S71
    if (l.pathN == 0) {
      allocs[l.alloc].isConst = false;
      allocs[l.alloc].constNew = false;
    }
    for (u32 j = 0; j < n; j++) writes.push(key(l.alloc, i + j));
    // S81: the padding of the storage the new object reuses, not storage obtained ([basic.indet]/1): not known
    u64 lo, hi;
    subRange(l, lo, hi);
    setPads(l.alloc, lo, hi, repr::Pad::Opaque);
  }
  // S62 (vacate): [expr.new]/27: the initialization of the object a placement new-expression created at `l` ended by an
  // exception: the storage holds no object; a member of a union leaves it without an active member (endLifetime), any other
  // place gets its entries in Alloc::ended and Alloc::vacant.
  void vacate(const Loc& l) {
    endLifetime(l);
    bool ended = false;
    for (u32 i = allocs[l.alloc].ended; i != NONE && !ended; i = endedEntries[i].next) {
      const StateEntry& e = endedEntries[i];
      if (e.pathN != l.pathN) continue;
      bool same = true;
      for (u32 j = 0; j < l.pathN && same; j++) same = statePaths[e.pathFrom + j] == l.path[j];
      ended = same;
    }
    if (!ended || vacantAt(l, true)) return;
    StateEntry e{allocs[l.alloc].vacant, statePaths.n, l.pathN, CState::Destructed};
    for (u32 j = 0; j < l.pathN; j++) statePaths.push(l.path[j]);
    endedEntries.push(e);
    allocs[l.alloc].vacant = endedEntries.n - 1;
  }
  // S66 (vacateArray in Machine.lean): vacate for the array object of type `ty` an array placement new-expression created at
  // `l`, and unless it is a union member left without an active member, entries in Alloc::ended and Alloc::vacant for each of
  // its innermost elements (leafPaths), so that their implicit destruction and accesses to them are undefined.
  void vacateArray(const Loc& l, TypeId ty) {
    vacate(l);
    if (!vacantAt(l, true)) return;
    Loc q = l;
    leafVacate(q, ty);
  }
  void leafVacate(Loc& q, TypeId ty) {
    const Type& T = types[ty];
    if (T.kind == TyKind::Array) {
      if (q.pathN >= kMaxPath) return;
      q.pathN++;
      for (u32 j = 0; j < T.bound; j++) {
        q.path[q.pathN - 1] = j;
        leafVacate(q, T.inner);
      }
      q.pathN--;
      return;
    }
    endLifetime(q);
    if (vacantAt(q, true)) return;
    StateEntry e{allocs[q.alloc].vacant, statePaths.n, q.pathN, CState::Destructed};
    for (u32 j = 0; j < q.pathN; j++) statePaths.push(q.path[j]);
    endedEntries.push(e);
    allocs[q.alloc].vacant = endedEntries.n - 1;
  }
  bool anyUnderway(u32 alloc) const {
    for (u32 i = allocs[alloc].states; i != NONE; i = stateEntries[i].next)
      if (underway(stateEntries[i].st)) return true;
    return false;
  }
  static bool samePathLoc(const Loc& a, const Loc& b) {
    if (a.pathN != b.pathN) return false;
    for (u32 i = 0; i < a.pathN; i++)
      if (a.path[i] != b.path[i]) return false;
    return true;
  }
  // The base class subobjects of the object at `l` of class `cls` (baseSubobjects): its non-virtual
  // part's, depth first, then its virtual base class subobjects and theirs.
  void baseSubobjects(const Loc& l, lookup::ClassId cls, Vec<Loc>& locs, Vec<lookup::ClassId>& cs) {
    nvSubs(l, cls, locs, cs, 100);
    if (const ClassLayout* c = L.cls(cls))
      for (u32 j = 0; j < c->vbasesN; j++) {
        u32 k = c->membersN + j;
        Loc s;
        if (!extend(l, &k, 1, s)) break;
        locs.push(s);
        cs.push(L.vbase(*c, j));
        nvSubs(s, L.vbase(*c, j), locs, cs, 100);
      }
  }
  // Whether the object at `o` is the one at `s`, of class `c`, or one of its base class subobjects
  // (isBaseOrSelf); `count`, if given, receives the number of `s`'s base class subobjects.
  bool isBaseOrSelf(const Loc& s, lookup::ClassId c, const Loc& o, u32* count = nullptr) {
    Vec<Loc> locs;
    Vec<lookup::ClassId> cs;
    baseSubobjects(s, c, locs, cs);
    bool r = samePathLoc(s, o);
    for (u32 i = 0; i < locs.n && !r; i++) r = samePathLoc(locs[i], o);
    if (count) *count = locs.n;
    free(locs.p);
    free(cs.p);
    return r;
  }
  // The object of which the subobject at `l` is a base class subobject and which is not one itself
  // (latticeRoot), with its base class subobjects (withBases).
  bool latticeOf(const Loc& l, Vec<Loc>& locs, Vec<lookup::ClassId>& cs) {
    Loc r = l;
    while (r.pathN > 0 && baseStep(r, r.pathN - 1)) r.pathN--;
    TypeId at = typeAt(allocs[r.alloc].ty, r.path, r.pathN);
    if (types[at].kind != TyKind::Class) return false;
    locs.push(r);
    cs.push(types[at].cls);
    baseSubobjects(r, types[at].cls, locs, cs);
    return true;
  }
  // [I] The object under construction or destruction among the candidates whose constructor or
  // destructor runs innermost, the one with the fewest base class subobjects (innermost).
  bool innermost(const Vec<Loc>& locs, const Vec<lookup::ClassId>& cs, u32& which, CState& st) {
    bool found = false;
    u32 best = 0;
    for (u32 i = 0; i < locs.n; i++) {
      CState s;
      if (!stateOf(locs[i], s) || !underway(s)) continue;
      Vec<Loc> bl;
      Vec<lookup::ClassId> bc;
      baseSubobjects(locs[i], cs[i], bl, bc);
      u32 n = bl.n;
      free(bl.p);
      free(bc.p);
      if (!found || n < best) {
        found = true;
        best = n;
        which = i;
        st = s;
      }
    }
    return found;
  }
  // [class.base.init]/18 (checkBaseInit): a member function called for the object the object expression
  // refers to, under construction and before the mem-initializers for its base classes have completed.
  bool checkBaseInit(const Loc& l) {
    CState s;
    if (stateOf(l, s) && s == CState::Started)
      return ub("[class.base.init]/18", "a member function called before the mem-initializers for base classes have completed");
    return true;
  }
  // [basic.life]/7, /8 (checkLifetimeCall): a member function called for an object outside its lifetime
  // that is not under construction or destruction.
  bool checkLifetimeCall(const Loc& l) {
    if (!implicitActive(l, false)) return false;
    // S60: an object within a member of a union that is not its active member is not within its lifetime
    // ([class.union.general]/2, [basic.life]/1), whatever its construction states, which setActive removed; not a read of
    // the union's record (checkActive), the call accessing no member of it
    {
      const Alloc& a = allocs[l.alloc];
      for (u32 i = 0; i < l.pathN; i++) {
        if (!unionAt(l, i)) continue;
        const Cell& c = cells[a.cellFrom + cellIndex(a.ty, l.path, i)];
        if (!c.init) return ub("[basic.life]/7", "a member function called for a member of a union that has no active member");
        if (c.v.i != l.path[i]) return ub("[basic.life]/7", "a member function called for a member of a union that is not its active member");
      }
    }
    CState s;
    if (stateOf(l, s) && (s == CState::Unconstructed || s == CState::Destructed))
      return ub("[basic.life]/7", "a member function called for an object outside its lifetime");
    // S61: one whose lifetime an explicit destructor call ended, or within one (Alloc::ended)
    // S69: a reuse (endedCase)
    int ec = endedCase(l);
    if (ec == 2) return partlyStop();
    if (ec == 1) {
      // S71: one whose lifetime implicit object creation did not begin (Alloc::unbegun)
      if (listHas(allocs[l.alloc].unbegun, l.path, l.pathN, true))
        return ub("[basic.life]/7", "a member function called for an object whose lifetime has not begun: a subobject, not of an implicit-lifetime type, of an object implicit object creation created ([intro.object]/13's note), or an object within one");
      if (listHas(allocs[l.alloc].reused, l.path, l.pathN, true))
        return ub("[basic.life]/7, /8", "a member function called for an object whose storage a placement new-expression reused for an object not nested within it, whose lifetime has ended ([basic.life]/2)");
      return ub("[basic.life]/7", "a member function called for an object outside its lifetime");
    }
    return true;
  }
  bool nontrivialCtor(lookup::ClassId c) const {
    for (u32 i = 0; i < prog.nontrivialCtors.n; i++)
      if (prog.nontrivialCtors[i] == c) return true;
    return false;
  }
  bool hasPlan(lookup::ClassId c) const {
    for (u32 i = 0; i < prog.dtors.n; i++)
      if (prog.dtors[i].cls == c) return true;
    return false;
  }
  // [class.cdtor]/3 (checkDerivedBases): converting the object at `l` of class `cls` to its base class
  // `b`, each base class subobject of a class derived from `b` has begun its construction and not
  // completed its destruction.
  bool checkDerivedBases(const Loc& l, lookup::ClassId cls, lookup::ClassId b) {
    if (constPhase) return true;
    if (allocs[l.alloc].states == NONE) return true;
    Vec<Loc> locs;
    Vec<lookup::ClassId> cs;
    baseSubobjects(l, cls, locs, cs);
    bool good = true;
    for (u32 i = 0; i < locs.n && good; i++) {
      if (cs[i] == b || !derivesFrom(cs[i], b)) continue;
      CState s;
      if (!stateOf(locs[i], s)) continue;
      if (s == CState::Unconstructed)
        good = ub("[class.cdtor]/3", "a conversion to a base class through a base class subobject whose construction has not started");
      else if (s == CState::Destructed)
        good = ub("[class.cdtor]/3", "a conversion to a base class through a base class subobject whose destruction has completed");
    }
    free(locs.p);
    free(cs.p);
    return good;
  }
  // [class.cdtor]/1, /3 (checkStarted): an expression refers to a member or (`base`) a base class
  // subobject of the object at `l` of class `cls`.
  bool checkStarted(const Loc& l, lookup::ClassId cls, bool base) {
    if (constPhase) return true;
    CState s;
    if (!stateOf(l, s)) return true;
    if (s == CState::Unconstructed) {
      if (nontrivialCtor(cls))
        return ub("[class.cdtor]/1", base ? "a base class of an object referred to before its constructor begins"
                                          : "a non-static member of an object referred to before its constructor begins");
      return ub("[class.cdtor]/3", base ? "a conversion to a base class of an object whose construction has not started"
                                        : "a pointer to or the value of a non-static member of an object whose construction has not started");
    }
    if (s == CState::Destructed) {
      if (hasPlan(cls))
        return ub("[class.cdtor]/1", base ? "a base class of an object referred to after its destructor finished"
                                          : "a non-static member of an object referred to after its destructor finished");
      return ub("[class.cdtor]/3", base ? "a conversion to a base class of an object whose destruction has completed"
                                        : "a pointer to or the value of a non-static member of an object whose destruction has completed");
    }
    return true;
  }
  // The member or base class subobject `k` of the object at `l`, of class `cls`, that an expression
  // refers to (stepChecked).
  bool stepChecked(const Loc& l, lookup::ClassId cls, u32 k, Loc& out) {
    if (!stepTo(l, cls, k, false, out)) return false;
    const ClassLayout* c = L.cls(cls);
    if (!c) return true;
    bool base = k < c->nbases || k >= c->membersN;
    if (!checkStarted(l, cls, base)) return false;
    if (c->isVirtualSlot(k) || k >= c->membersN) {
      TypeId bt = typeAt(allocs[out.alloc].ty, out.path, out.pathN);
      if (types[bt].kind == TyKind::Class && !checkDerivedBases(l, cls, types[bt].cls)) return false;
    }
    return true;
  }
  // The member or base class subobject `k` of the object of class `cls` that the glvalue designating
  // the object at `l` refers to (memberStep).
  bool memberStep(Loc& l, lookup::ClassId cls, u32 k) {
    // S68: the object at the start of storage an allocation function call returned, by the class of the object expression
    if (!resolveAt(l, types.classT(cls))) return false;
    if (!live(l.alloc)) return false;
    // [expr.ref]/10: the object expression designates an object of its class
    TypeId at = typeAt(allocs[l.alloc].ty, l.path, l.pathN);
    if (types[at].kind != TyKind::Class || types[at].cls != cls)
      return ub("[expr.ref]/10", "member access through a glvalue that does not designate an object of the class");
    if (l.pathN >= kMaxPath) return internal("subobjects nested too deeply");
    Loc nl;
    if (!stepChecked(l, cls, k, nl)) return false;
    l = nl;
    return true;
  }
  // [class.cdtor]/4 (checkSibling): a virtual call through an explicit class member access whose object
  // expression refers to the object at `o`, in the lattice of the object under construction or
  // destruction whose constructor or destructor runs innermost, but not it or one of its bases.
  bool checkSibling(const Loc& o) {
    if (!anyUnderway(o.alloc)) return true;
    Vec<Loc> locs;
    Vec<lookup::ClassId> cs;
    bool good = true;
    u32 w;
    CState s;
    if (latticeOf(o, locs, cs) && innermost(locs, cs, w, s) && !isBaseOrSelf(locs[w], cs[w], o)) {
      // the object expression refers to the lattice's root, the complete object (MODEL.md 9.1 [I]), or
      // to one of its base class subobjects
      bool root = locs[0].pathN == o.pathN;
      for (u32 i = 0; root && i < o.pathN; i++) root = locs[0].path[i] == o.path[i];
      good = root ? ub("[class.cdtor]/4", "a virtual function called through an object expression that refers to the complete object of the object under construction or destruction, not to it or a base class subobject of it")
                  : ub("[class.cdtor]/4", "a virtual function called through an object expression that refers to a base class subobject of the complete object of the object under construction or destruction, not to it or a base class subobject of it");
    }
    free(locs.p);
    free(cs.p);
    return good;
  }
  // A new object: zero-initialized ([dcl.init.general]/5) or not initialized.
  // In the constant mode an object of class type created within the evaluation is an allocation as any other (S53;
  // alloc in Machine.lean): what its initialization and destruction invoke is checked where the machine meets it.
  u32 alloc(TypeId ty, bool zero) { return allocRaw(ty, zero); }
  u32 allocRaw(TypeId ty, bool zero) {
    Vec<TypeId> tys;
    L.cellTypes(types, ty, tys);
    Alloc a{ty, true, cells.n, tys.n};
    if (zero) zeroCells(ty, cells);
    else
      for (u32 i = 0; i < tys.n; i++) cells.push(Cell{false, Val()});
    free(tys.p);
    L.cellBits(types, ty, 0, cellW, cellLoc);
    allocs.push(a);
    return allocs.n - 1;
  }
  // A new object holding a value.
  u32 allocVal(TypeId ty, const Val& v) {
    u32 a = alloc(ty, false);
    place(allocs[a].cellFrom, v);
    return a;
  }
  // The cells from `at` replaced by a value.
  void place(u32 at, const Val& v) {
    // S72: an indeterminate or erroneous value is a cell without one, marked indeterminate or not (storeVal in Machine.lean)
    if (v.kind == VK::Unset) {
      cells[at] = Cell{false, Val(), v.i != 0};
      return;
    }
    if (v.kind != VK::Obj) {
      cells[at] = Cell{true, v};
      return;
    }
    for (u32 k = 0; k < v.objN; k++) cells[at + k] = objCells[v.objFrom + k];
  }
  // S70 (Machine.lean's accessChar, Basic.narrowChar, Basic.corresponding, typeAccess, accessValue): [basic.lval]/11.
  // accessChar: char and unsigned char, through which an object of any type is type-accessible (not signed char).
  static bool accessChar(const Types& ty, TypeId t) {
    return ty.isBasic(t, Basic::Char) || ty.isBasic(t, Basic::UChar);
  }
  // The narrow character types ([basic.fundamental]/7), one byte whose bit patterns each represent a distinct value.
  static bool narrowChar(Basic b) { return b == Basic::Char || b == Basic::SChar || b == Basic::UChar || b == Basic::Char8; }
  // [basic.fundamental]/2: the corresponding signed or unsigned standard integer type (none for char).
  static bool corresponding(Basic o, Basic r) {
    auto pair = [&](Basic a, Basic b) { return (o == a && r == b) || (o == b && r == a); };
    return pair(Basic::SChar, Basic::UChar) || pair(Basic::Short, Basic::UShort) || pair(Basic::Int, Basic::UInt) ||
           pair(Basic::Long, Basic::ULong) || pair(Basic::LLong, Basic::ULLong);
  }
  enum class TypeAccess : u8 { Same, Value, Repr, Bad };
  // typeAccess: an access through a glvalue of the scalar type `tref` to an object of the scalar type `tobj`.
  TypeAccess typeAccess(TypeId tref, TypeId tobj) {
    TypeId r = unqual(tref), o = unqual(tobj);
    if (overload::similar(types, r, o)) return TypeAccess::Same;
    bool rb = types[r].kind == TyKind::Basic, ob = types[o].kind == TyKind::Basic;
    if (rb && ob) {
      if (corresponding(types[o].basic, types[r].basic)) return TypeAccess::Value;
      if (accessChar(types, r)) return narrowChar(types[o].basic) ? TypeAccess::Value : TypeAccess::Repr;
      return TypeAccess::Bad;
    }
    return accessChar(types, r) ? TypeAccess::Repr : TypeAccess::Bad;
  }
  // accessValue: the value of type `to` with the representation the value `v` of type `fr` has ([basic.fundamental]/3,
  // /6, /7, /9: the value congruent modulo 2^N).
  Val accessValue(TypeId fr, TypeId to, Val v) {
    TypeId f = unqual(fr), o = unqual(to);
    if (v.kind == VK::Int && types[f].kind == TyKind::Basic && types[o].kind == TyKind::Basic && f != o)
      v.i = convertBits(t, types[o].basic, v.i);
    return v;
  }
  // S80 (reprWriteStop in Machine.lean): a modification through a glvalue of type char or unsigned char of an object of another
  // type than a narrow character type: [expr.assign]/2 (CWG2901) and the implementations' byte give different values.
  bool reprWriteStop() {
    return stop("not in the reference yet", "a modification through a glvalue of type char or unsigned char of an object of another type than a narrow character type, whose value [expr.assign]/2 (CWG2901) replaces with the value congruent to the value written while implementations replace one byte of its object representation, is not in the reference yet");
  }
  // [basic.lval]/11: an object is type-accessible through a glvalue of its own type. A scalar glvalue for a class or array
  // object accesses its object representation; with char or unsigned char that is allowed (S70: not signed char), otherwise
  // undefined. S70: a scalar object through a scalar glvalue by typeAccess. S80: a read through char or unsigned char of
  // another type reads its representation (reprRead), a modification (`write`) stops.
  bool checkAccess(const Loc& l, TypeId ty, bool write = false) {
    TypeId at = typeAt(allocs[l.alloc].ty, l.path, l.pathN);
    bool cls = types[ty].kind == TyKind::Class;
    if (cls && at == ty) return true;
    if (cls || types[at].kind == TyKind::Class || types[at].kind == TyKind::Array) {
      if (!cls && accessChar(types, unqual(ty))) return write ? reprWriteStop() : true;
      return ub("[basic.lval]/11", "access to an object through a glvalue of an unrelated type");
    }
    // a reference, which is not an object ([dcl.ref]/1): the machine reads the cell holding what it refers to
    if (types[at].kind == TyKind::Ref) return true;
    switch (typeAccess(ty, at)) {
      case TypeAccess::Same: case TypeAccess::Value: return true;
      case TypeAccess::Repr: return write ? reprWriteStop() : true;
      case TypeAccess::Bad: break;
    }
    return ub("[basic.lval]/11", "access to an object of a scalar type through a glvalue of a scalar type through which it is not type-accessible: not similar to the object's type, to the signed or unsigned type corresponding to it, or to char or unsigned char");
  }
  // S80 (reprWanted in Machine.lean): a read through char or unsigned char of an object of a class, array or scalar type other
  // than a narrow character type, which reads the object's representation.
  bool reprWanted(TypeId ty, TypeId here) {
    if (!accessChar(types, unqual(ty))) return false;
    TyKind k = types[here].kind;
    if (k == TyKind::Class || k == TyKind::Array) return true;
    if (k == TyKind::Ref) return false;
    return typeAccess(ty, here) == TypeAccess::Repr;
  }
  // S80 (cellScalar in Machine.lean): the state of a cell for repr::encode, with why its bytes are not known if they are not.
  repr::Scalar cellScalar(const Cell& c, const char*& why) const {
    repr::Scalar sc;
    why = "";
    if (c.indet) {
      if (c.repr) why = "bytes implicit object creation created an object over";
      else sc.k = repr::SK::Indet;
      return sc;
    }
    if (!c.init) { sc.k = repr::SK::Err; return sc; }
    if (c.v.kind == VK::Int) { sc.k = repr::SK::Int; sc.v = c.v.i; return sc; }
    why = "the object representation of a pointer, a pointer to member, a std::nullptr_t or a record of the dynamic type, which needs provenance";
    return sc;
  }
  // S80 (byteAt in Machine.lean): byte 0 of the object representation of the object at `l` (MODEL.md 9.1's S80 [D]: computed from
  // the cells), with the cell read (`ci`, NONE if none) and why the byte is not known if it is not.
  repr::Byte byteAt(const Loc& l, u32& ci, const char*& why) {
    ci = NONE;
    why = "";
    const Alloc& a = allocs[l.alloc];
    u64 base = a.region != NONE ? a.regionOff : 0;
    u64 s = base + L.offsetOf(t, types, a.ty, l.path, l.pathN);
    Vec<RegionObj> os;
    Loc w;
    w.alloc = l.alloc;
    w.pathN = 0;
    bool outside;
    const char* wwhy = "";
    repr::Byte b;
    if (!overlapObjs(l.alloc, s, s + 1, w, a.ty, base, WalkPart{}, os, outside, wwhy, 1000)) {
      free(os.p);
      why = wwhy;
      return b;
    }
    // S81: a byte of a bit-field, or of padding, as its bits (repr::regionBytesP): the bit-fields' from their cells, the others
    // the padding state's (padAt; a region allocation's not known); before S81 both opaque
    Vec<repr::Leaf> leaves;
    const RegionObj* o = nullptr;
    for (u32 i = 0; i < os.n; i++) {
      TyKind k = types[os[i].ty].kind;
      if (k == TyKind::Class || k == TyKind::Array) continue;
      leaves.push(leafOf(a, os[i]));
      if (!o && os[i].off <= s && s < os[i].off + os[i].size) o = &os[i];
    }
    // S85: a record of the dynamic type's bytes opaque (recordLeaves; before, read as padding)
    u32 nScal = leaves.n;
    recordLeaves(os.p, os.n, leaves);
    bool inRecord = false;
    for (u32 i = nScal; i < leaves.n; i++) inRecord = inRecord || (leaves[i].off <= s && s < leaves[i].off + 8);
    // S84: a region allocation's its own, by its own offsets (before S84 not known)
    repr::regionBytesP(t, types, L, leaves.p, leaves.n, [&](u64 x) { return padAt(a, x - base); }, s, s + 1, &b);
    free(leaves.p);
    if (!o && inRecord) why = "the object representation of a pointer, a pointer to member, a std::nullptr_t or a record of the dynamic type, which needs provenance";
    else if (!o) why = "padding, or a byte no scalar object within its lifetime occupies";
    else if (types[o->ty].kind == TyKind::Ref) why = "a byte of a reference";
    else {
      ci = cellIndex(a.ty, o->path, o->pathN);
      cellScalar(cells[a.cellFrom + ci], why);
      // S82: a byte holding extra bits of a bit-field wider than its type
      repr::Leaf lf = leafOf(a, *o);
      if (lf.field && L.valueWidth(t, types, lf.ty, lf.w) < lf.w)
        why = "the padding bits of a bit-field wider than its type, not known after a store to it, to which the draft gives no value (Clang writes zero bits, GCC keeps them), or where the machine does not know the padding";
      else if (!*why) why = "padding, or a byte no scalar object within its lifetime occupies";
    }
    free(os.p);
    return b;
  }
  // S85 (recordLeaves in Machine.lean; a bug since S81): of each class object among `os` whose class has a record of the dynamic
  // type of its own (ClassLayout::vptr, its first 8 bytes), a leaf whose bytes are opaque (a pointer's, DESIGN.md component 1);
  // before, they read as padding.
  void recordLeaves(const RegionObj* os, u32 n, Vec<repr::Leaf>& out) {
    for (u32 i = 0; i < n; i++) {
      if (types[os[i].ty].kind != TyKind::Class) continue;
      const ClassLayout* c = L.cls(types[os[i].ty].cls);
      if (!c || !c->vptr) continue;
      repr::Leaf lf;
      lf.off = os[i].off;
      lf.ty = types.basic(Basic::ULong);
      lf.plain = false;
      out.push(lf);
    }
  }
  // S81 (regionLeaves.leafOf in Machine.lean): the leaf of the scalar object `o` of allocation `al`, a bit-field's with its bits.
  repr::Leaf leafOf(const Alloc& al, const RegionObj& o) {
    repr::Leaf lf;
    lf.off = o.off;
    lf.ty = o.ty;
    const char* why;
    lf.val = cellScalar(cells[al.cellFrom + cellIndex(al.ty, o.path, o.pathN)], why);
    TyKind k = types[o.ty].kind;
    lf.plain = k != TyKind::Ref;
    if (o.pathN > 0) {
      TypeId at = typeAt(al.ty, o.path, o.pathN - 1);
      if (types[at].kind == TyKind::Class) {
        const ClassLayout* c = L.cls(types[at].cls);
        u32 m = o.path[o.pathN - 1];
        if (c && m < c->membersN && m >= c->nbases && L.width(*c, m) != 0) {
          lf.plain = false;
          lf.field = true;
          lf.sh = L.shift(*c, m);
          lf.w = L.width(*c, m);
        }
      }
    }
    return lf;
  }
  // S80 (reprRead in Machine.lean): the lvalue-to-rvalue conversion of a glvalue of type char or unsigned char designating an
  // object of another type than a narrow character type: the value of byte 0 of its object representation ([conv.lval]/3.4,
  // CWG2901, for an integer or enumeration object; MODEL.md 9.1's S80 [I] for the others); `carry`: S72's marked read.
  bool reprRead(const Loc& l, TypeId ty, bool carry, Val& v) {
    u32 ci;
    const char* why;
    repr::Byte b = byteAt(l, ci, why);
    if (ci != NONE) reads.push(key(l.alloc, ci));
    v = Val();
    switch (b.k) {
      case repr::BK::Val: {
        TypeId u = unqual(ty);
        v.kind = VK::Int;
        v.i = convertBits(t, types[u].kind == TyKind::Basic ? types[u].basic : Basic::UChar, b.v);
        return true;
      }
      case repr::BK::Indet:
        if (carry) { v.kind = VK::Unset; v.i = 1; return true; }
        if (ucharLike(unqual(ty)))
          return ub("[basic.indet]/2", "read of an indeterminate value of unsigned char type where it is none of the uses that may produce one (the initialization of or assignment to an object of that type, an operand of a conditional, comma or cast to that type the use carries, a discarded-value expression): an integral promotion, another conversion, an operand of a built-in operator or a condition");
        return ub("[basic.indet]/2", "read through a glvalue of type char, which is not an unsigned ordinary character type, of a byte of the object representation of an object whose value is indeterminate ([basic.indet]/1)");
      case repr::BK::Err:
        if (carry) { v.kind = VK::Unset; v.i = 0; return true; }
        return stop("erroneous", "read of an uninitialized object [basic.indet]/2");
      case repr::BK::Opaque: break;
    }
    char m[700];
    snprintf(m, sizeof m, "a read through a glvalue of type char or unsigned char of a byte of an object representation the machine does not know (%s) is not in the reference yet", why);
    return stop("not in the reference yet", m);
  }
  // S80 (invalidBool, invalidBoolRead in Machine.lean): a bool cell holding a value other than 0 and 1, which implicit object
  // creation created over a byte that is no value representation of bool; its read is undefined ([conv.lval]/3.3).
  bool invalidBool(TypeId ty, const Val& v) {
    return v.kind == VK::Int && types.isBasic(unqual(ty), Basic::Bool) && v.i > 1;
  }
  bool invalidBoolRead() {
    return ub("[conv.lval]/3", "read of a bool whose object representation (a byte implicit object creation created it over) is no value representation of bool, whose only values are false (byte 0) and true (byte 1)");
  }

  // S68 (implicit object creation in the storage an allocation function call returned, Machine.lean's S68 section; MODEL.md
  // 9.1's S68 [D], 9.4's S68 [I]).
  // curAlloc, storageRoot: the allocation that holds what is now at the start of the storage of allocation `a`
  // (Alloc::reusedBy, followed), and the first allocation of its storage (Alloc::reuses, followed back).
  u32 curAlloc(u32 a) const {
    for (u32 f = 0; f < 1000 && a < allocs.n && allocs[a].reusedBy != NONE; f++) a = allocs[a].reusedBy;
    return a;
  }
  u32 storageRoot(u32 a) const {
    if (a < allocs.n && allocs[a].region != NONE) return allocs[a].region;   // S69
    for (u32 f = 0; f < 1000 && a < allocs.n && allocs[a].reuses != NONE; f++) a = allocs[a].reuses;
    return a;
  }
  // canonStart: the pointer to the start of storage whose object a placement new-expression of another type replaced, as the
  // pointer to the start of what is there now; every other pointer unchanged.
  Ptr canonStart(const Ptr& p) const {
    // S70: the start of a non-allocating call's region whose implicit object creation chose the empty set: its pointer argument
    if (p.kind == PK::Whole && !p.past && p.pathN == 0 && p.alloc < allocs.n && allocs[p.alloc].view && allocs[p.alloc].viewDone)
      return allocs[p.alloc].viewPtr;
    if (p.kind == PK::Whole && !p.past && p.pathN == 0 && p.alloc < allocs.n && allocs[p.alloc].reusedBy != NONE) {
      Ptr q = p;
      q.alloc = curAlloc(p.alloc);
      return q;
    }
    return p;
  }
  // createsAlive: implicit object creation creating an object of type `ty` starts the lifetime of it and of each of its
  // subobjects ([intro.object]/13 and its note; [basic.types.general]/8, [class.prop]/8): no reference member, no record of
  // the dynamic type.
  bool createsAlive(TypeId ty, u32 fuel = 1000) const {
    if (fuel == 0) return false;
    const Type& x = types[ty];
    switch (x.kind) {
      case TyKind::Array: return createsAlive(x.inner, fuel - 1);
      case TyKind::Class: {
        const ClassLayout* c = L.cls(x.cls);
        if (!c || !c->implicitLifetime || c->dynamic) return false;
        for (u32 k = 0; k < c->membersN; k++)
          if (!createsAlive(L.member(*c, k), fuel - 1)) return false;
        return true;
      }
      case TyKind::Ref: case TyKind::Func: return false;
      case TyKind::Basic: return !types.isBasic(ty, Basic::Void);
      default: return true;
    }
  }
  // subTypes: the types of an object of type `ty` and of its subobjects, without cv-qualification, each integer type as its
  // signed counterpart ([basic.lval]/11).
  TypeId normTy(TypeId t) {
    if (types.isBasic(t, Basic::UInt)) return types.basic(Basic::Int);
    if (types.isBasic(t, Basic::UShort)) return types.basic(Basic::Short);
    if (types.isBasic(t, Basic::ULong)) return types.basic(Basic::Long);
    if (types.isBasic(t, Basic::ULLong)) return types.basic(Basic::LLong);
    if (types.isBasic(t, Basic::UChar)) return types.basic(Basic::SChar);
    return unqual(t);
  }
  void subTypes(TypeId ty, Vec<TypeId>& out, u32 fuel = 1000) {
    if (fuel == 0) return;
    out.push(normTy(ty));
    const Type x = types[ty];
    if (x.kind == TyKind::Array) subTypes(x.inner, out, fuel - 1);
    else if (x.kind == TyKind::Class) {
      const ClassLayout* c = L.cls(x.cls);
      if (c)
        for (u32 k = 0; k < c->membersN; k++) subTypes(L.member(*c, k), out, fuel - 1);
    }
  }
  // unrelatedAt: no object of a type `ty` is type-accessible through can be within its lifetime at the address of the
  // object of type `here` there ([intro.object]/9, [basic.lval]/11): neither type is that of a subobject of the other, no
  // empty class, `ty` not char or unsigned char, `here` not unsigned char (S70: before, any character type for both).
  bool unrelatedAt(TypeId here, TypeId ty) {
    if (accessChar(types, unqual(ty)) || unqual(here) == types.basic(Basic::UChar)) return false;
    Vec<TypeId> hs, ts;
    subTypes(here, hs);
    subTypes(ty, ts);
    bool ok = true;
    for (u32 i = 0; ok && i < hs.n; i++)
      if (types[hs[i]].kind == TyKind::Class) {
        const ClassLayout* c = L.cls(types[hs[i]].cls);
        if (!c || c->empty) ok = false;
      }
    for (u32 i = 0; ok && i < ts.n; i++)
      if (types[ts[i]].kind == TyKind::Class) {
        const ClassLayout* c = L.cls(types[ts[i]].cls);
        if (!c || c->empty) ok = false;
      }
    TypeId nt = normTy(ty), nh = normTy(here);
    for (u32 i = 0; ok && i < hs.n; i++)
      if (hs[i] == nt) ok = false;
    for (u32 i = 0; ok && i < ts.n; i++)
      if (ts[i] == nh) ok = false;
    free(hs.p);
    free(ts.p);
    return ok;
  }
  // S71 (implicitLifetimeTy in Machine.lean): an implicit-lifetime type ([basic.types.general]/8).
  bool implicitLifetimeTy(TypeId ty) {
    TypeId t = unqual(ty);
    const Type& x = types[t];
    switch (x.kind) {
      case TyKind::Array: return true;
      case TyKind::Class: { const ClassLayout* c = L.cls(x.cls); return c && c->implicitLifetime; }
      case TyKind::Ref: case TyKind::Func: return false;
      case TyKind::Basic: return !types.isBasic(t, Basic::Void);
      default: return true;
    }
  }
  // unbegunPaths in Machine.lean (S71): the paths, after `pre`, of the outermost subobjects of an object of type `ty` that are
  // not of implicit-lifetime types, and of its reference members ([basic.life]/3), appended to `out` each as its length and its
  // steps; false where the machine cannot represent the object (a class with a record of the dynamic type).
  bool unbegunPaths(TypeId ty, Vec<u32>& out, Vec<u32>& pre, u32 fuel = 1000) {
    if (fuel == 0) return false;
    const Type x = types[ty];
    auto emit = [&](u32 extra, bool withExtra) {
      out.push(pre.n + (withExtra ? 1 : 0));
      for (u32 j = 0; j < pre.n; j++) out.push(pre[j]);
      if (withExtra) out.push(extra);
    };
    switch (x.kind) {
      case TyKind::Array: {
        if (!implicitLifetimeTy(x.inner)) {
          for (u32 j = 0; j < x.bound; j++) emit(j, true);
          return true;
        }
        Vec<u32> sub, e;
        bool ok = unbegunPaths(x.inner, sub, e, fuel - 1);
        free(e.p);
        if (ok && sub.n > 0)
          for (u32 j = 0; j < x.bound; j++)
            for (u32 i = 0; i < sub.n; i += sub[i] + 1) {
              out.push(pre.n + 1 + sub[i]);
              for (u32 k = 0; k < pre.n; k++) out.push(pre[k]);
              out.push(j);
              for (u32 k = 0; k < sub[i]; k++) out.push(sub[i + 1 + k]);
            }
        free(sub.p);
        return ok;
      }
      case TyKind::Class: {
        const ClassLayout* c = L.cls(x.cls);
        if (!c || !c->implicitLifetime || c->dynamic) return false;
        if (c->isUnion) return true;
        for (u32 k = 0; k < c->membersN; k++) {
          TypeId mt = L.member(*c, k);
          if (!implicitLifetimeTy(mt)) {
            emit(k, true);
            continue;
          }
          pre.push(k);
          bool ok = unbegunPaths(mt, out, pre, fuel - 1);
          pre.n--;
          if (!ok) return false;
        }
        return true;
      }
      case TyKind::Ref: case TyKind::Func: return false;
      case TyKind::Basic: return !types.isBasic(ty, Basic::Void);
      default: return true;
    }
  }
  // elemUnbegun in Machine.lean (S71): the per-element paths for an array of `ty` implicit object creation creates; a class that
  // is not an implicit-lifetime class the element itself (one path of length 0).
  bool elemUnbegun(TypeId ty, Vec<u32>& out) {
    if (implicitLifetimeTy(ty)) {
      Vec<u32> pre;
      bool ok = unbegunPaths(unqual(ty), out, pre);
      free(pre.p);
      return ok;
    }
    if (types[unqual(ty)].kind == TyKind::Class) {
      out.push(0);
      return true;
    }
    return false;
  }
  static u64 countPaths(const Vec<u32>& ps) {
    u64 n = 0;
    for (u32 i = 0; i < ps.n; i += ps[i] + 1) n++;
    return n;
  }
  // unbegunIn in Machine.lean (S71): the entries of Alloc::ended and Alloc::unbegun of the elements `lo` to `m` of an array
  // whose element has the paths `ps`.
  void addUnbegun(u32 a, const Vec<u32>& ps, u64 lo, u64 m) {
    for (u64 j = lo; j < m; j++)
      for (u32 i = 0; i < ps.n; i += ps[i] + 1) {
        u32 n = ps[i] + 1;
        if (n > kMaxPath) continue;
        for (u32 h = 0; h < 2; h++) {
          u32* head = h == 0 ? &allocs[a].ended : &allocs[a].unbegun;
          StateEntry e{*head, statePaths.n, n, CState::Destructed};
          statePaths.push(static_cast<u32>(j));
          for (u32 k = 0; k < ps[i]; k++) statePaths.push(ps[i + 1 + k]);
          endedEntries.push(e);
          *head = endedEntries.n - 1;
        }
      }
  }
  // decayStart in Machine.lean (S73): [conv.array]/1 for a glvalue of the array type `ty` designating the start of the storage
  // `a0` of an allocation function call: (a) holding no object, implicit object creation's choice for `ty`, the pointer to the
  // first element of its first element; (b) holding objects, the object of a type similar to `ty` at the start (startObjs), the
  // choice revised (implicitRevise) or the scalar a placement new-expression created first made that array (implicitAround),
  // else undefined where kEmpty says so, else a stop; (c) reused, the same for what is there now.
  bool decayStart(u32 a0, TypeId ty, Ptr& out) {
    u32 a = curAlloc(a0);
    TypeId T = unqual(ty);
    // S74: the region of a call of a non-allocating form (viewDecay; before S74 a stop)
    if (allocs[a].view) {
      u32 b;
      int r = viewDecay(a, T, out, b);
      if (r != 0) return r > 0;
      a0 = b;
      a = curAlloc(b);
    }
    return decayStartAt(a0, a, T, out);
  }
  // viewDecay in Machine.lean (S74): [conv.array]/1 at the start of a non-allocating call's region `a`: 1 with `out` the result, 0
  // with `b` the allocation whose start decayStartAt reads (the call's storage the argument is the start of, or `a` holding the
  // objects implicit object creation chose), -1 on a stop or undefined behavior. The empty set: the object the argument points to or
  // one of a type similar to T pointer-interconvertible with it ([expr.static.cast]/12); chosen for an earlier operation and none
  // such, undefined where kEmpty holds of the argument's object, else a stop; otherwise viewChoose's choice for T.
  int viewDecay(u32 a, TypeId T, Ptr& out, u32& b) {
    b = a;
    Ptr p = allocs[a].viewPtr;
    bool done = allocs[a].viewDone;
    Loc l;
    if (p.kind == PK::Null || !objectPath(p, l)) {
      stop("internal", "the pointer argument of a non-allocating call's region");
      return -1;
    }
    const Alloc& bl = allocs[p.alloc];
    auto elemAt = [&](const Loc& q) {
      out = Ptr();
      out.kind = PK::Elem;
      out.alloc = q.alloc;
      out.pathN = q.pathN;
      for (u32 i = 0; i < q.pathN; i++) out.path[i] = q.path[i];
      out.idx = 0;
      out.bound = arrayLen(typeAt(allocs[q.alloc].ty, q.path, q.pathN));
    };
    if (bl.live && bl.call && l.pathN == 0) {
      allocs[a].viewDone = true;
      b = p.alloc;
      return 0;
    }
    if (!bl.live) {
      allocs[a].viewDone = true;
      elemAt(l);
      return 1;
    }
    Vec<Loc> ic;
    interconvertibleAll(bl.ty, l, ic);
    int found = -1;
    for (u32 i = 0; i < ic.n && found < 0; i++)
      if (overload::similar(types, unqual(typeAt(bl.ty, ic[i].path, ic[i].pathN)), T)) found = static_cast<int>(i);
    if (found >= 0) {
      Loc q = ic[found];
      free(ic.p);
      allocs[a].viewDone = true;
      elemAt(q);
      return 1;
    }
    free(ic.p);
    if (done) {
      if (kEmpty(false, true, typeAt(bl.ty, l.path, l.pathN), 1, T)) {
        ub("[conv.array]/1, [expr.static.cast]/12, [intro.object]/10", "an array-to-pointer conversion of a glvalue at the start of the region of a call of a non-allocating form, implicit object creation having created no object there for an earlier operation, where no object of a type similar to its type is or can be: the object the pointer argument points to is neither nested within such an object nor contains it");
        return -1;
      }
      stop("not in the reference yet", "an array-to-pointer conversion of a glvalue designating the start of the region of a call of a non-allocating form, of an array type no object the pointer argument points to or is pointer-interconvertible with has, after implicit object creation chose to create no object there for an earlier operation, is not in the reference yet");
      return -1;
    }
    Ptr q;
    int r = viewChoose(a, T, false, q);
    if (r < 0) return -1;
    if (r > 0) {
      Loc ql;
      if (q.kind == PK::Null || !objectPath(q, ql)) {
        stop("internal", "the empty set's pointer for an array-to-pointer conversion");
        return -1;
      }
      elemAt(ql);
      return 1;
    }
    return 0;
  }
  // decayStart's cases (a) to (c) for the allocation `a` (curAlloc of `a0`).
  bool decayStartAt(u32 a0, u32 a, TypeId T, Ptr& out) {
    const Alloc& al = allocs[a];
    u32 n = arrayLen(T);
    auto elemPtr = [&](const Loc& q, u32 bound) {
      out = Ptr();
      out.kind = PK::Elem;
      out.alloc = a;
      out.pathN = q.pathN;
      for (u32 i = 0; i < q.pathN; i++) out.path[i] = q.path[i];
      out.idx = 0;
      out.bound = bound;
    };
    u64 size = allocs[a0].callN, sz = sizeOf(T);
    if (al.noObj) {
      if (sz > size) {
        char m[400];
        snprintf(m, sizeof m, "an array-to-pointer conversion of a glvalue of an array type of %llu bytes designating the start of the storage an allocation function returned for %llu bytes: implicit object creation creates no object of that type there, so the result of the glvalue is no object of a type similar to its type",
                 static_cast<unsigned long long>(sz), static_cast<unsigned long long>(size));
        return ub("[conv.array]/1, [intro.object]/13", m);
      }
      if (!implicitChoose(a, T, false)) return false;
      markArith(a);
      Loc q{a, {}, 1};
      q.path[0] = 0;
      elemPtr(q, n);
      return true;
    }
    Loc q{a, {}, 0};
    if (findStart(al.ty, q, T, false, false, true)) {
      markArith(a);
      elemPtr(q, arrayLen(typeAt(allocs[a].ty, q.path, q.pathN)));
      return true;
    }
    if (al.implicit) {
      bool done;
      if (!implicitRevise(a, T, false, done)) return false;
      if (done) {
        markArith(a);
        Loc z{a, {}, 1};
        z.path[0] = 0;
        elemPtr(z, n);
        return true;
      }
    }
    const Alloc& bl = allocs[a];
    TypeId et = types[T].kind == TyKind::Array ? types[T].inner : T;
    TypeId U = unqual(bl.ty);
    if (!bl.implicit && bl.reuses == NONE && U == unqual(et) && !bl.isConst && !bl.constNew && bl.states == NONE &&
        bl.ended == NONE && bl.vacant == NONE && types[U].kind != TyKind::Class && types[U].kind != TyKind::Array &&
        sizeOf(U) > 0 && size / sizeOf(U) == n) {
      if (!implicitAround(a)) return false;
      Loc z{a, {}, 0};
      elemPtr(z, n);
      return true;
    }
    // S71's classAround for the object of class type a placement new-expression created first, where the maximal array of its
    // class is `ty`: the pointer to its first element, that object (aroundPtr)
    if (!bl.implicit && types[U].kind == TyKind::Class && U == unqual(et)) {
      u32 b, m;
      if (!classAround(a, b, m)) return false;
      if (b != NONE && m == n) {
        out = Ptr();
        out.kind = PK::Whole;
        out.alloc = a;
        return true;
      }
    }
    const Alloc& cl = allocs[a];
    Loc f{a, {}, 0};
    if (types[cl.ty].kind == TyKind::Array) {
      f.pathN = 1;
      f.path[0] = 0;
    }
    TypeId H;
    u64 need;
    bool hAccess;
    startUse(cl, typeAt(cl.ty, f.path, f.pathN), H, need, hAccess);
    if (kEmpty(false, hAccess, H, need, T))
      return ub("[conv.array]/1, [intro.object]/10, /13, [expr.add]/4", "an array-to-pointer conversion of a glvalue at the start of the storage an allocation function returned, where no object of a type similar to its type can be, given the earlier operations: the object they used there is neither nested within such an object nor contains it, or is not an element of an array of as many elements as they used");
    if (const char* w = reviseCase(cl, typeAt(cl.ty, f.path, f.pathN)))
      return reviseStop("an array-to-pointer conversion of a glvalue designating the start of storage an allocation function returned, of another array type than the objects implicit object creation created there,", w);
    return stop("not in the reference yet", "an array-to-pointer conversion of a glvalue designating the start of storage an allocation function returned, of another array type than the objects created there, of which implicit object creation may have created one containing them ([intro.object]/2, /13), is not in the reference yet");
  }
  // decayAt in Machine.lean (S73): the array-to-pointer conversion ([conv.array]/1) of a glvalue of the array type `ty` at `l`:
  // at the start of an allocation function call's storage within its duration, decayStart; otherwise the pointer to the first
  // element of the array object there, undefined where the object there is not of a type similar to `ty` (before S73 not
  // checked); storage whose duration ended unchanged.
  bool decayAt(const Loc& l, TypeId ty, Ptr& out) {
    const Alloc& a = allocs[l.alloc];
    if (l.pathN == 0 && a.call && a.live) return decayStart(l.alloc, ty, out);
    TypeId here = typeAt(a.ty, l.path, l.pathN);
    if (a.live && !overload::similar(types, unqual(here), unqual(ty)))
      return ub("[conv.array]/1", "an array-to-pointer conversion of a glvalue whose result is not an object of a type similar to its type");
    out = Ptr();
    out.kind = PK::Elem;
    out.alloc = l.alloc;
    out.pathN = l.pathN;
    for (u32 i = 0; i < l.pathN; i++) out.path[i] = l.path[i];
    out.idx = 0;
    out.bound = arrayLen(here);
    return true;
  }
  // markNeed in Machine.lean (S73): an operation needed `k` elements of the array implicit object creation created (Alloc::need).
  void markNeed(u32 a, u64 k) {
    if (a < allocs.n && allocs[a].implicit && allocs[a].call && k > allocs[a].need) allocs[a].need = k;
  }
  // `down` of interconvertible in Machine.lean: the object at `p` and, going down, the objects pointer-interconvertible with it
  // (each member of a union, the base class subobjects and the first member of a standard-layout class; not a bit-field), in
  // preorder.
  void interDown(TypeId root, const Loc& p, Vec<Loc>& out, u32 fuel) {
    out.push(p);
    if (fuel == 0 || p.pathN >= kMaxPath) return;
    TypeId at = typeAt(root, p.path, p.pathN);
    if (types[at].kind != TyKind::Class) return;
    const ClassLayout* c = L.cls(types[at].cls);
    if (!c) return;
    if (!c->isUnion && !c->standardLayout) return;
    for (u32 k = 0; k < c->membersN; k++) {
      if (c->isUnion ? L.width(*c, k) != 0 : !interKid(at, k)) continue;
      Loc q = p;
      q.path[q.pathN++] = k;
      interDown(root, q, out, fuel - 1);
    }
  }
  // startObjs in Machine.lean (S73): the paths of the objects at the start of an object of type `root` a pointer to its start can
  // point to: the object, those pointer-interconvertible with one of these, and an array's first element, transitively; in
  // Machine.lean's order (a path may occur twice; only the first occurrence is found).
  void startGo(TypeId root, const Loc& p, u32 f, Vec<Loc>& out) {
    if (f == 0) return;
    Vec<Loc> here;
    interDown(root, p, here, 1000);
    for (u32 i = 0; i < here.n; i++) out.push(here[i]);
    for (u32 i = 0; i < here.n; i++) {
      const Type& at = types[typeAt(root, here[i].path, here[i].pathN)];
      if (at.kind != TyKind::Array || here[i].pathN >= kMaxPath) continue;
      Loc q = here[i];
      q.path[q.pathN++] = 0;
      startGo(root, q, f - 1, out);
    }
    free(here.p);
  }
  void startObjs(TypeId root, u32 alloc, Vec<Loc>& out) {
    Loc z;
    z.alloc = alloc;
    z.pathN = 0;
    startGo(root, z, 8, out);
  }
  // The first of startObjs (from the second, `skipSelf`) of type `want`, or (`byValue`) of a scalar type type-accessible through
  // `want` by its value (typeAccess's Value), or (`similar`) of a type similar to `want`.
  // activeAlong in Machine.lean (S84): the object at `l` lies within the active member of every union on its path (the union's
  // record, its first cell, holds the member's index and is not indeterminate, [class.union.general]/2): a member of a union that is
  // not its active member, or of a union implicit object creation created, is no object a pointer converted from void* points to
  // ([expr.static.cast]/12, [intro.object]/1).
  bool activeAlong(const Loc& l) const {
    const Alloc& a = allocs[l.alloc];
    for (u32 i = 0; i < l.pathN; i++) {
      if (!unionAt(l, i)) continue;
      const Cell& c = cells[a.cellFrom + cellIndex(a.ty, l.path, i)];
      if (c.indet || !c.init || c.v.i != static_cast<decltype(c.v.i)>(l.path[i])) return false;
    }
    return true;
  }
  bool findStart(TypeId root, Loc& l, TypeId want, bool byValue, bool skipSelf = false, bool similar = false,
                 bool activeOnly = false) {
    Vec<Loc> ss;
    startObjs(root, l.alloc, ss);
    bool found = false;
    for (u32 i = skipSelf ? 1 : 0; i < ss.n && !found; i++) {
      // S84: only objects within the active members of the unions on their paths (activeAlong)
      if (activeOnly && !activeAlong(ss[i])) continue;
      TypeId at = typeAt(root, ss[i].path, ss[i].pathN);
      bool ok = similar ? overload::similar(types, unqual(at), unqual(want))
                : byValue ? types[at].kind != TyKind::Class && types[at].kind != TyKind::Array && typeAccess(want, at) == TypeAccess::Value
                          : unqual(at) == want;
      if (ok) {
        l = ss[i];
        found = true;
      }
    }
    free(ss.p);
    return found;
  }
  // startChain in Machine.lean (S73): the types, cv-unqualified, of the objects at the start of an object of type `ty`.
  void startChain(TypeId ty, Vec<TypeId>& out, u32 fuel = 1000) {
    if (fuel == 0) return;
    TypeId u = unqual(ty);
    out.push(u);
    const Type x = types[u];
    if (x.kind == TyKind::Array) {
      if (x.bound != 0) startChain(x.inner, out, fuel - 1);
    } else if (x.kind == TyKind::Class) {
      const ClassLayout* c = L.cls(x.cls);
      if (!c) return;
      for (u32 k = 0; k < c->membersN; k++)
        if (L.offsets[c->membersFrom + k] == 0 && L.width(*c, k) == 0) startChain(L.member(*c, k), out, fuel - 1);
    }
  }
  // kEmpty in Machine.lean (S73; MODEL.md 9.4's S73 [I]): no set of implicitly created objects at the start gives an object of a
  // type equal to `T` (normAccess where `tAccess`, else unqual) there with the earlier operations defined: an object of type `H`
  // there (compared by normAccess where `hAccess`), an element of an array of at least `need` of them.
  bool kEmpty(bool tAccess, bool hAccess, TypeId H, u64 need, TypeId T) {
    Vec<TypeId> ch, ct;
    startChain(H, ch);
    startChain(T, ct);
    auto nT = [&](TypeId x) { return tAccess ? normTy(x) : unqual(x); };
    auto nH = [&](TypeId x) { return hAccess ? normTy(x) : unqual(x); };
    bool risky = false, c1 = false, c2 = false;
    auto riskyTy = [&](TypeId x) {
      const Type& X = types[x];
      if (X.kind == TyKind::Class) {
        const ClassLayout* c = L.cls(X.cls);
        return !c || c->empty || c->dynamic || c->vbasesN != 0;
      }
      if (X.kind == TyKind::Array) return accessChar(types, unqual(X.inner));
      return accessChar(types, x);
    };
    for (u32 i = 0; i < ch.n; i++) {
      if (riskyTy(ch[i])) risky = true;
      if (nT(ch[i]) == nT(T)) c1 = true;
    }
    for (u32 i = 0; i < ct.n; i++) {
      if (riskyTy(ct[i])) risky = true;
      if (need <= 1) {
        if (nH(ct[i]) == nH(H)) c2 = true;
      } else if (types[ct[i]].kind == TyKind::Array && nH(types[ct[i]].inner) == nH(H) && types[ct[i]].bound >= need) {
        c2 = true;
      }
    }
    free(ch.p);
    free(ct.p);
    return !risky && !c1 && !c2;
  }
  // reviseCase in Machine.lean (S73): why the choice, an array of `E`, is not revised where some set of implicitly created objects
  // could give the operation defined behavior; the rest of a stop's message, or null.
  const char* reviseCase(const Alloc& al, TypeId E) {
    if (!al.implicit) return nullptr;
    if (al.arith) return "after pointer arithmetic or a pointer to an element used them, which would need the choice revised where pointers into the old objects exist (a revision after arithmetic), is not in the reference yet";
    TyKind k = types[unqual(E)].kind;
    if (k == TyKind::Class || k == TyKind::Array)
      return "of a class or array type, which would need the choice revised where locations within the old objects may be held by an evaluation in progress (a revision of a class or array chosen first), is not in the reference yet";
    return nullptr;
  }
  bool reviseStop(const char* op, const char* w) {
    char m[900];
    snprintf(m, sizeof m, "%s %s", op, w);
    return stop("not in the reference yet", m);
  }
  // startUse in Machine.lean (S73): the object at the start the earlier operations used, of type `H`, the elements of an array of
  // it they needed, and whether `H` compares by normAccess.
  void startUse(const Alloc& al, TypeId here, TypeId& H, u64& need, bool& hAccess) const {
    if (al.implicit) {
      H = here;
      need = al.need;
      hAccess = !al.arith;
    } else {
      H = al.ty;
      need = 1;
      hAccess = false;
    }
  }
  // markArith in Machine.lean (S71): a pointer other than the start designates an element of the implicitly created array.
  void markArith(u32 a) {
    if (a < allocs.n && allocs[a].implicit) allocs[a].arith = true;
  }
  // implicitChoose: implicit object creation's choice in the storage `a` of an allocation function call that holds no object,
  // at the first operation whose definedness depends on it, through a glvalue of type `ty` or (`arith`) pointer arithmetic
  // on a pointer to `ty`: the maximal array of `ty` that fits, its elements' values indeterminate ([basic.indet]/1).
  bool implicitChoose(u32 a, TypeId ty, bool arith) {
    TypeId T = unqual(ty);
    u64 n = allocs[a].callN;
    u64 sz = sizeOf(T), al = alignOf(T);
    char m[400];
    if (n == 0) {
      if (arith)
        return ub("[expr.add]/4, [intro.object]/13", "pointer arithmetic on the pointer a request for zero size returned, which points to no array element: no object fits in its storage ([basic.stc.dynamic.allocation]/2)");
      return ub("[basic.stc.dynamic.allocation]/2", "indirection through a pointer returned from a request for zero size");
    }
    if (sz > n) {
      if (arith) {
        snprintf(m, sizeof m, "pointer arithmetic on a pointer to the storage an allocation function returned for %llu bytes, in which implicit object creation creates no object of the pointer's type (%llu bytes): it points to no array element",
                 static_cast<unsigned long long>(n), static_cast<unsigned long long>(sz));
        return ub("[expr.add]/4, [intro.object]/13", m);
      }
      snprintf(m, sizeof m, "an access through a glvalue of a type of %llu bytes to the storage an allocation function returned for %llu bytes, in which implicit object creation creates no object of that type: no set of implicitly created objects gives the program defined behavior",
               static_cast<unsigned long long>(sz), static_cast<unsigned long long>(n));
      return ub("[intro.object]/13, /14", m);
    }
    // S71: the subobjects whose lifetimes the creation does not start (unbegunPaths, elemUnbegun)
    Vec<u32> ps;
    bool okp;
    if (arith) okp = elemUnbegun(T, ps);
    else if (implicitLifetimeTy(T)) {
      Vec<u32> pre;
      okp = unbegunPaths(T, ps, pre);
      free(pre.p);
    } else okp = false;
    if (!okp) {
      free(ps.p);
      if (types[T].kind == TyKind::Class && !arith) {
        const ClassLayout* c = L.cls(types[T].cls);
        if (!(c && c->implicitLifetime && !c->dynamic))
          return ub("[intro.object]/13, [basic.life]/8", "an access, member access or member function call through a glvalue of a class that is not an implicit-lifetime class ([class.prop]/8) to storage an allocation function returned holding no object a new-expression created: implicit object creation creates no object of the class there, so none is within its lifetime");
      }
      return stop("not in the reference yet", "implicit object creation of an object of a type the machine does not represent so created (a class with a record of the dynamic type), in storage an allocation function returned, is not in the reference yet");
    }
    if (al > allocs[a].storageAlign()) {
      free(ps.p);
      return stop("not in the reference yet", "implicit object creation of an object more aligned than the storage an allocation function returned is not in the reference yet");
    }
    u64 cnt = n / sz, per = L.cellCount(types, T);
    if (static_cast<unsigned __int128>(cnt) * per > 1048576 || static_cast<unsigned __int128>(cnt) * countPaths(ps) > 1048576) {
      free(ps.p);
      return stop("limit", "the array of objects implicit object creation creates in the storage an allocation function returned exceeds the machine's capacity");
    }
    TypeId aty = types.array(false, T, static_cast<u32>(cnt));
    Vec<TypeId> tys;
    L.cellTypes(types, aty, tys);
    Alloc& b = allocs[a];
    b.ty = aty;
    b.cellFrom = cells.n;
    b.cellN = tys.n;
    for (u32 i = 0; i < tys.n; i++) cells.push(Cell{false, Val(), true});
    free(tys.p);
    L.cellBits(types, aty, 0, cellW, cellLoc);
    b.noObj = false;
    b.implicit = true;
    b.states = b.ended = b.vacant = b.unbegun = NONE;
    b.isConst = b.constNew = false;
    b.arith = arith;
    addUnbegun(a, ps, 0, cnt);
    free(ps.p);
    return true;
  }
  // implicitRevise in Machine.lean (S71): implicit object creation's choice revised for an operation through `ty` (`arith`:
  // pointer arithmetic) where the array chosen first, of a scalar type, was used only through the storage's start: the maximal
  // array of `ty`, the first element's value, mark and end of lifetime carried to the object of the old type (or one
  // type-accessible through it by its value) pointer-interconvertible with its first element. `done` once revised.
  bool implicitRevise(u32 a, TypeId ty, bool arith, bool& done) {
    done = false;
    const Alloc& al = allocs[a];
    if (!al.call || !al.implicit || !al.live || al.arith || al.placedFirst || al.view || al.region != NONE || al.reuses != NONE ||
        al.reusedBy != NONE || al.regions != NONE || al.around != NONE || al.isConst || al.states != NONE || al.vacant != NONE)
      return true;
    const Type rt = types[al.ty];
    if (rt.kind != TyKind::Array) return true;
    TypeId E = unqual(rt.inner);
    if (types[E].kind == TyKind::Class || types[E].kind == TyKind::Array) return true;
    bool end0 = false;
    for (u32 i = al.ended; i != NONE; i = endedEntries[i].next) {
      const StateEntry& e = endedEntries[i];
      if (e.pathN == 1 && statePaths[e.pathFrom] == 0) end0 = true;
      else return true;
    }
    TypeId T = unqual(ty);
    u64 n = al.callN, sz = sizeOf(T), algn = alignOf(T);
    if (sz == 0 || sz > n || algn > al.storageAlign()) return true;
    Vec<u32> ps;
    bool okp;
    if (arith) okp = elemUnbegun(T, ps);
    else if (implicitLifetimeTy(T)) {
      Vec<u32> pre;
      okp = unbegunPaths(T, ps, pre);
      free(pre.p);
    } else okp = false;
    u64 m = n / sz;
    if (!okp || static_cast<unsigned __int128>(m) * countPaths(ps) > 1048576 ||
        static_cast<unsigned __int128>(m) * L.cellCount(types, T) > 1048576) {
      free(ps.p);
      return true;
    }
    TypeId nty = types.array(false, T, static_cast<u32>(m));
    // S73: among the objects at the start (startObjs; before S73 those pointer-interconvertible with the new first element)
    Loc g{a, {}, 0};
    bool found = findStart(nty, g, E, false);
    if (!found) {
      g = Loc{a, {}, 0};
      found = findStart(nty, g, E, true);
    }
    // not within a union, nor within a subobject whose lifetime the creation does not begin
    for (u32 j = 1; found && j < g.pathN; j++) {
      TypeId pt = typeAt(nty, g.path, j);
      if (types[pt].kind == TyKind::Class) {
        const ClassLayout* c = L.cls(types[pt].cls);
        if (c && c->isUnion) found = false;
      }
    }
    for (u32 i = 0; found && i < ps.n; i += ps[i] + 1) {
      u32 len = ps[i] + 1;
      if (len > g.pathN) continue;
      bool pref = true;
      for (u32 k = 0; k < ps[i] && pref; k++) pref = g.path[1 + k] == ps[i + 1 + k];
      if (pref) found = false;
    }
    if (!found) {
      free(ps.p);
      return true;
    }
    Cell old = cells[al.cellFrom];
    TypeId qt = typeAt(nty, g.path, g.pathN);
    Vec<TypeId> tys;
    L.cellTypes(types, nty, tys);
    u32 from = cells.n, ci = cellIndex(nty, g.path, g.pathN);
    for (u32 i = 0; i < tys.n; i++) cells.push(Cell{false, Val(), true});
    if (!old.indet) cells[from + ci] = Cell{old.init, old.init ? accessValue(E, qt, old.v) : old.v, false};
    Alloc& b = allocs[a];
    b.ty = nty;
    b.cellFrom = from;
    b.cellN = tys.n;
    free(tys.p);
    L.cellBits(types, nty, 0, cellW, cellLoc);
    b.ended = b.unbegun = NONE;
    b.arith = arith;
    addUnbegun(a, ps, 0, m);
    if (end0) listAdd(&allocs[a].ended, g.path, g.pathN);
    free(ps.p);
    done = true;
    return true;
  }
  // resolveAt: the object an operation through a glvalue of type `ty` designates where `l` is the start of the storage of an
  // allocation function call: holding no object, implicitly created (implicitChoose); then the object at the start of that
  // type, an array's first element, or pointer-interconvertible with it; otherwise undefined where no object of a type `ty`
  // is type-accessible through can be within its lifetime there (unrelatedAt), else a stop.
  // S70 (Machine.lean's viewTarget, viewNope, viewChoose, viewLoc): implicit object creation by a call of a non-allocating
  // form, chosen at the first operation through a type on the pointer to its region's start.
  // viewTarget: the empty set's answer (the pointer argument, or an object of type T pointer-interconvertible with what it
  // points to) where the operation is defined on it; false where not.
  // S76 (isBitFieldAt in Machine.lean): whether the object at `path` of an object of type `root` is a bit-field.
  bool isBitFieldAt(TypeId root, const u32* path, u32 n) const {
    if (n == 0) return false;
    TypeId at = typeAt(root, path, n - 1);
    if (types[at].kind != TyKind::Class) return false;
    const ClassLayout* c = L.cls(types[at].cls);
    u32 k = path[n - 1];
    return c && k < c->membersN && k >= c->nbases && L.width(*c, k) != 0;
  }
  // S76 (familyOverlap in Machine.lean): the objects within their lifetime of the allocations `fam` of a storage root overlapping
  // [s, e) of its storage, appended to `all`, by allocation in `parts`; false on a stop.
  struct FamPart { u32 x, from, n; };
  bool familyOverlap(const Vec<u32>& fam, u64 s, u64 e, Vec<RegionObj>& all, Vec<FamPart>& parts) {
    for (u32 i = 0; i < fam.n; i++) {
      u32 x = fam[i];
      Loc l;
      l.alloc = x;
      l.pathN = 0;
      u64 base = allocs[x].region != NONE ? allocs[x].regionOff : 0;
      const char* why = "";
      bool outside;
      u32 from = all.n;
      if (!overlapObjs(x, s, e, l, allocs[x].ty, base, WalkPart{}, all, outside, why, 1000)) return viewNope(why);
      familyPaths(x, all, from);   // S73
      parts.push(FamPart{x, from, all.n - from});
    }
    return true;
  }
  // S80 (regionLeaves, Repr.regionBytes in Machine.lean): the bytes [s, e) of the storage the scalar objects within their lifetime
  // among `all` occupy, into `out`.
  // S81: the leaves of the scalar objects within their lifetime among `all` (regionLeaves in Machine.lean).
  void regionLeavesOf(const Vec<RegionObj>& all, const Vec<FamPart>& parts, Vec<repr::Leaf>& out) {
    for (u32 pi = 0; pi < parts.n; pi++) {
      const Alloc& al = allocs[parts[pi].x];
      for (u32 j = parts[pi].from; j < parts[pi].from + parts[pi].n; j++) {
        TyKind k = types[all[j].ty].kind;
        if (k == TyKind::Class || k == TyKind::Array) continue;
        out.push(leafOf(al, all[j]));
      }
    }
    // S85: the records of the dynamic type's bytes opaque (recordLeaves)
    for (u32 pi = 0; pi < parts.n; pi++) recordLeaves(all.p + parts[pi].from, parts[pi].n, out);
  }
  // S80 (createdCells in Machine.lean): the cell of an object of the scalar type T implicit object creation creates over the n
  // bytes bs: their decoded value, a bool's invalid byte as its value (read undefined), indeterminate, erroneous, or not known.
  Cell createdCell(TypeId T, const repr::Byte* bs, u32 n) { return cellOfDecoded(repr::decode(t, types, L, T, bs, n)); }
  // S81 (cellOfDecoded in Machine.lean)
  static Cell cellOfDecoded(const repr::Decoded& d) {
    switch (d.k) {
      case repr::DK::Val: case repr::DK::Invalid: return Cell{true, intVal(d.v), false, false};
      case repr::DK::Indet: return Cell{false, Val(), true, false};
      case repr::DK::Err: return Cell{false, Val(), false, false};
      case repr::DK::Opaque: break;
    }
    return Cell{false, Val(), true, true};
  }
  // S81 (scalarParts, createdObjCells in Machine.lean): the cells `out` (from cell 0 of an object of type T) of the scalar
  // subobjects, at `path` (pn steps) of type ty at offset `off`, of an object implicit object creation creates at byte `base` of
  // the storage root over the leaves `lv` with the root's padding state `root`: each `repr::decode` of its bytes, a bit-field's
  // `repr::decodeField` of its bits; none within a union or a reference.
  void createdParts(TypeId T, u32* path, u32 pn, TypeId ty, u64 off, const repr::Leaf* lv, u32 ln, const Alloc& root,
                    const Vec<u32>& fam, u64 base, Cell* out, u32 fuel) {
    if (fuel == 0 || pn >= kMaxPath) return;
    // S84: each byte's padding state from the allocation of the root's family that holds it (familyPadAt)
    auto pad = [&](u64 x) { return familyPadAt(root, fam, x); };
    const Type& x = types[ty];
    if (x.kind == TyKind::Array) {
      u64 es = sizeOf(x.inner);
      for (u32 k = 0; k < x.bound; k++) {
        path[pn] = k;
        createdParts(T, path, pn + 1, x.inner, off + k * es, lv, ln, root, fam, base, out, fuel - 1);
      }
      return;
    }
    if (x.kind == TyKind::Class) {
      const ClassLayout* c = L.cls(x.cls);
      if (!c || c->isUnion) return;
      Vec<Kid> kids;
      classKids(*c, false, off, kids);
      for (u32 i = 0; i < kids.n; i++) {
        path[pn] = kids[i].k;
        if (kids[i].part.k == PartK::Bits) {
          // S82: of a bit-field wider than its type its value bits (Layouts.valueWidth)
          u32 w = L.valueWidth(t, types, kids[i].ty, kids[i].part.w);
          repr::BitK bits[64];
          repr::Decoded d;
          if (w <= 64) {
            repr::regionBits(t, types, L, lv, ln, pad, 8 * (base + kids[i].off) + kids[i].part.sh, w, bits);
            d = repr::decodeField(t, types, L, kids[i].ty, w, bits);
          }
          out[cellIndex(T, path, pn + 1)] = cellOfDecoded(d);
        } else {
          createdParts(T, path, pn + 1, kids[i].ty, kids[i].off, lv, ln, root, fam, base, out, fuel - 1);
        }
      }
      free(kids.p);
      return;
    }
    if (x.kind == TyKind::Ref) return;
    u32 sz = static_cast<u32>(sizeOf(ty));
    repr::Byte bs[16];
    repr::Decoded d;
    if (sz <= 16) {
      repr::regionBytesP(t, types, L, lv, ln, pad, base + off, base + off + sz, bs);
      d = repr::decode(t, types, L, ty, bs, sz);
    }
    out[cellIndex(T, path, pn)] = cellOfDecoded(d);
  }
  // S81: the cells of `cnt` objects of type T implicit object creation creates from byte `s` of the storage root `r` on over the
  // objects `all` (createdCells and createdObjCells in Machine.lean, before the reuse), appended to `out`.
  void createdOf(TypeId T, const Vec<RegionObj>& all, const Vec<FamPart>& parts, const Vec<u32>& fam, u32 r, u64 s, u64 cnt,
                 Vec<Cell>& out) {
    Vec<repr::Leaf> lv;
    regionLeavesOf(all, parts, lv);
    const Alloc root = allocs[r];
    u64 sz = sizeOf(T);
    u32 cn = L.cellCount(types, T);
    for (u64 k = 0; k < cnt; k++) {
      u32 from = out.n;
      for (u32 j = 0; j < cn; j++) out.push(Cell{false, Val(), true, true});
      u32 path[kMaxPath];
      createdParts(T, path, 0, T, 0, lv.p, lv.n, root, fam, s + k * sz, out.p + from, 1000);
    }
    free(lv.p);
  }
  // S84 (valueBits in Machine.lean): the bit ranges [lo, hi), from the start of an object of type T implicit object creation
  // creates, of the value representations of its scalar subobjects (scalarParts): a scalar's bytes, a bit-field's value bits; every
  // other bit a padding bit ([basic.types.general]/2).
  struct BitRange { u64 lo, hi; };
  void valueBitsOf(TypeId ty, u64 off, Vec<BitRange>& out, u32 fuel) {
    if (fuel == 0) return;
    const Type& x = types[ty];
    if (x.kind == TyKind::Array) {
      u64 es = sizeOf(x.inner);
      for (u32 k = 0; k < x.bound; k++) valueBitsOf(x.inner, off + k * es, out, fuel - 1);
      return;
    }
    if (x.kind == TyKind::Class) {
      const ClassLayout* c = L.cls(x.cls);
      if (!c || c->isUnion) return;
      Vec<Kid> kids;
      classKids(*c, false, off, kids);
      for (u32 i = 0; i < kids.n; i++) {
        if (kids[i].part.k == PartK::Bits) {
          u64 st = 8 * kids[i].off + kids[i].part.sh;
          out.push(BitRange{st, st + L.valueWidth(t, types, kids[i].ty, kids[i].part.w)});
        } else
          valueBitsOf(kids[i].ty, kids[i].off, out, fuel - 1);
      }
      free(kids.p);
      return;
    }
    if (x.kind == TyKind::Ref) return;
    out.push(BitRange{8 * off, 8 * (off + sizeOf(ty))});
  }
  // S84 (padOfBits in Machine.lean): the padding state of a byte's padding bits (`isPad`) from the states `bs` the storage's bits
  // had before the creation, by [basic.indet]/1's order, else their values (repr::Pad::ofByte); false without a padding bit.
  static bool padOfBits(const bool* isPad, const repr::BitK* bs, repr::Pad& out) {
    bool any = false, indet = false, opaque = false, err = false;
    u64 v = 0;
    for (u32 j = 0; j < 8; j++) {
      if (!isPad[j]) continue;
      any = true;
      switch (bs[j]) {
      case repr::BitK::Indet: indet = true; break;
      case repr::BitK::Opaque: opaque = true; break;
      case repr::BitK::Err: err = true; break;
      case repr::BitK::One: v += u64(1) << j; break;
      default: break;
      }
    }
    if (!any) return false;
    out = indet ? repr::Pad::Indet : opaque ? repr::Pad::Opaque : err ? repr::Pad::Err : repr::Pad::ofByte(v);
    return true;
  }
  // S84 (createdPads in Machine.lean): the padding states of the padding bytes of `cnt` objects of type T implicit object creation
  // creates from byte `s` of the storage root `r` (family `fam`) on, over the objects `all` before the reuse, by their own offsets
  // from `off0`, in ranges (coalescePads): MODEL.md 9.4's S84 [I], reading (a) extended to the created objects' padding bits.
  struct PadRun { u64 lo, hi; repr::Pad p; };
  void createdPadsOf(TypeId T, const Vec<RegionObj>& all, const Vec<FamPart>& parts, const Vec<u32>& fam, u32 r, u64 s, u64 off0,
                     u64 cnt, Vec<PadRun>& out) {
    Vec<repr::Leaf> lv;
    regionLeavesOf(all, parts, lv);
    const Alloc root = allocs[r];
    createdPadsLv(T, lv, [&](u64 x) { return familyPadAt(root, fam, x); }, s, off0, cnt, out);
    free(lv.p);
  }
  // S87 (createdPads in Machine.lean, factored out of createdPadsOf): the same over the leaves `lv` and the padding state `pad` of
  // the storage's bytes before the creation.
  template <class PadF>
  void createdPadsLv(TypeId T, const Vec<repr::Leaf>& lv, PadF pad, u64 s, u64 off0, u64 cnt, Vec<PadRun>& out) {
    Vec<BitRange> vb;
    valueBitsOf(T, 0, vb, 1000);
    u64 sz = sizeOf(T);
    Vec<u8> masks;   // 8 per byte of T: 1 for a padding bit
    bool anyPad = false;
    for (u64 b = 0; b < sz; b++)
      for (u32 j = 0; j < 8; j++) {
        u64 i = 8 * b + j;
        bool val = false;
        for (u32 k = 0; k < vb.n && !val; k++) val = vb[k].lo <= i && i < vb[k].hi;
        masks.push(val ? 0 : 1);
        anyPad = anyPad || !val;
      }
    free(vb.p);
    if (anyPad) {
      for (u64 k = 0; k < cnt; k++)
        for (u64 b = 0; b < sz; b++) {
          bool isPad[8];
          bool some = false;
          for (u32 j = 0; j < 8; j++) {
            isPad[j] = masks[b * 8 + j] != 0;
            some = some || isPad[j];
          }
          if (!some) continue;
          repr::BitK bs[8];
          repr::regionBits(t, types, L, lv.p, lv.n, pad, 8 * (s + k * sz + b), 8, bs);
          repr::Pad p;
          if (!padOfBits(isPad, bs, p)) continue;
          u64 x = off0 + k * sz + b;
          if (out.n > 0 && out[out.n - 1].hi == x && out[out.n - 1].p == p) out[out.n - 1].hi = x + 1;
          else out.push(PadRun{x, x + 1, p});
        }
    }
    free(masks.p);
  }
  // S87 (memberPads in Machine.lean): the padding states of the padding bytes of member `k` of the union at the first `n` steps of
  // `l` that [class.union.general]/5 implicitly creates there while another member is active, by its allocation's own offsets, from
  // the storage before the switch (MODEL.md 9.4's S87 [I], S84's reading (a) of [obj.lifetime]/5 extended); none where the storage
  // walk fails.
  void memberPadsOf(const Loc& l, u32 n, u32 k, Vec<PadRun>& out) {
    const Alloc& a = allocs[l.alloc];
    u64 base = a.region != NONE ? a.regionOff : 0;
    Loc u = l;
    u.pathN = n;
    u64 lo, hi;
    subRange(u, lo, hi);
    u64 sz = sizeOf(typeAt(a.ty, l.path, n));
    Vec<RegionObj> os;
    Loc w;
    w.alloc = l.alloc;
    w.pathN = 0;
    bool outside;
    const char* why = "";
    if (!overlapObjs(l.alloc, base + lo, base + lo + sz, w, a.ty, base, WalkPart{}, os, outside, why, 1000) || n >= kMaxPath) {
      free(os.p);
      return;
    }
    Vec<repr::Leaf> lv;
    for (u32 i = 0; i < os.n; i++) {
      TyKind kk = types[os[i].ty].kind;
      if (kk == TyKind::Class || kk == TyKind::Array) continue;
      lv.push(leafOf(a, os[i]));
    }
    recordLeaves(os.p, os.n, lv);
    free(os.p);
    Loc m = l;
    m.pathN = n;
    m.path[m.pathN++] = k;
    TypeId T = typeAt(a.ty, m.path, m.pathN);
    createdPadsLv(T, lv, [&](u64 x) { return padAt(a, x - base); }, base + lo, lo, 1, out);
    free(lv.p);
  }
  // S84 (createdWide, markWide in Machine.lean): of the cells `made` of `cnt` objects of type T created from byte `s` on, those not
  // known whose scalar's bytes hold a byte whose padding state is WideStore, marked Cell::reprWide.
  void markWideOf(TypeId T, const Vec<u32>& fam, u32 r, u64 s, u64 cnt, Vec<Cell>& made) {
    bool anyWide = false;
    for (u32 i = 0; i < fam.n && !anyWide; i++)
      for (u32 e = allocs[fam[i]].pads; e != NONE && !anyWide; e = padEntries[e].next)
        anyWide = padEntries[e].p == repr::Pad::WideStore;
    if (!anyWide) return;
    const Alloc root = allocs[r];
    auto wideIn = [&](u64 lo, u64 hi) {
      for (u64 x = lo; x < hi; x++)
        if (familyPadAt(root, fam, x) == repr::Pad::WideStore) return true;
      return false;
    };
    u64 sz = sizeOf(T);
    auto mark = [&](u64 i) {
      if (i < made.n && made[i].repr) made[i].reprWide = true;
    };
    if (types[T].kind != TyKind::Class) {
      for (u64 k = 0; k < cnt; k++)
        if (wideIn(s + k * sz, s + (k + 1) * sz)) mark(k);
      return;
    }
    u32 n = L.cellCount(types, T);
    for (u64 k = 0; k < cnt; k++) {
      u32 path[kMaxPath];
      wideParts(T, path, 0, T, 0, s + k * sz, k * n, wideIn, mark, 1000);
    }
  }
  template <class WideIn, class Mark>
  void wideParts(TypeId T, u32* path, u32 pn, TypeId ty, u64 off, u64 base, u64 from, WideIn& wideIn, Mark& mark, u32 fuel) {
    if (fuel == 0 || pn >= kMaxPath) return;
    const Type& x = types[ty];
    if (x.kind == TyKind::Array) {
      u64 es = sizeOf(x.inner);
      for (u32 k = 0; k < x.bound; k++) {
        path[pn] = k;
        wideParts(T, path, pn + 1, x.inner, off + k * es, base, from, wideIn, mark, fuel - 1);
      }
      return;
    }
    if (x.kind == TyKind::Class) {
      const ClassLayout* c = L.cls(x.cls);
      if (!c || c->isUnion) return;
      Vec<Kid> kids;
      classKids(*c, false, off, kids);
      for (u32 i = 0; i < kids.n; i++) {
        path[pn] = kids[i].k;
        if (kids[i].part.k == PartK::Bits) {
          u64 st = 8 * (base + kids[i].off) + kids[i].part.sh;
          if (wideIn(st / 8, (st + L.valueWidth(t, types, kids[i].ty, kids[i].part.w) + 7) / 8))
            mark(from + cellIndex(T, path, pn + 1));
        } else
          wideParts(T, path, pn + 1, kids[i].ty, kids[i].off, base, from, wideIn, mark, fuel - 1);
      }
      free(kids.p);
      return;
    }
    if (x.kind == TyKind::Ref) return;
    if (wideIn(base + off, base + off + sizeOf(ty))) mark(from + cellIndex(T, path, pn));
  }
  // S76 (bytesState in Machine.lean): 0 every byte of [s, e) one of a scalar object within its lifetime (no bit-field or reference)
  // whose value is indeterminate, 1 every one of such an object whose value is erroneous, 2 otherwise.
  int bytesState(const Vec<RegionObj>& all, const Vec<FamPart>& parts, u64 s, u64 e) const {
    bool plain = true, allIndet = true, allErr = true;
    u64 total = 0;
    struct Iv { u64 lo, hi; };
    Vec<Iv> ivs;
    for (u32 pi = 0; pi < parts.n; pi++) {
      const Alloc& al = allocs[parts[pi].x];
      for (u32 j = parts[pi].from; j < parts[pi].from + parts[pi].n; j++) {
        const RegionObj& o = all[j];
        TyKind k = types[o.ty].kind;
        if (k == TyKind::Class || k == TyKind::Array) continue;
        if (k == TyKind::Ref || isBitFieldAt(al.ty, o.path, o.pathN)) plain = false;
        u64 lo = o.off > s ? o.off : s;
        u64 hi = o.off + o.size < e ? o.off + o.size : e;
        ivs.push(Iv{lo, hi});
        total += hi - lo;
        const Cell& c = cells[al.cellFrom + cellIndex(al.ty, o.path, o.pathN)];
        int st = c.indet ? (c.repr ? 2 : 0) : !c.init ? 1 : 2;
        if (st != 0) allIndet = false;
        if (st != 1) allErr = false;
      }
    }
    bool covered = total == e - s;
    for (u32 i = 0; i < ivs.n && covered; i++) {
      u32 cnt = 0;
      for (u32 j = 0; j < ivs.n; j++)
        if (ivs[j].lo < ivs[i].hi && ivs[i].lo < ivs[j].hi) cnt++;
      covered = cnt == 1;
    }
    free(ivs.p);
    if (!(plain && covered)) return 2;
    if (allIndet) return 0;
    if (allErr) return 1;
    return 2;
  }
  // S76 (viewLife in Machine.lean): whether the object at `l` (its canonical path), which the empty set's answer designates, is
  // within its lifetime: 0 within it, 1 outside it (endedCase, Alloc::vacant, a union with another active member or none, a
  // construction state not constructed), 2 undecided (S69's partly reused object it is within).
  int viewLife(const Loc& l) const {
    int ec = endedCase(l);
    if (ec != 0) return ec == 1 ? 1 : 2;
    if (vacantAt(l, false)) return 1;
    const Alloc& a = allocs[l.alloc];
    for (u32 j = 0; j < l.pathN; j++) {
      if (!unionAt(l, j)) continue;
      const Cell& c = cells[a.cellFrom + cellIndex(a.ty, l.path, j)];
      if (!(c.init && c.v.i == l.path[j])) return 1;
    }
    CState st;
    if (stateOf(l, st) && st != CState::Constructed) return 1;
    return 0;
  }
  // viewTarget: 1 with `out` the empty set's answer (the pointer argument, or an object of type T pointer-interconvertible with
  // what it points to) where the operation is defined on it, the object within its lifetime (S76, viewLife); 0 where not; -1 on a
  // stop (S76: the object a subobject of a partly reused one).
  int viewTarget(const Ptr& p, TypeId T, bool arith, Ptr& out) {
    Loc l;
    if (p.kind == PK::Null || !objectPath(p, l)) return 0;
    const Alloc& bl = allocs[p.alloc];
    if (!bl.live || (bl.call && bl.noObj && l.pathN == 0)) {
      out = p;
      return 1;
    }
    TypeId here = typeAt(bl.ty, l.path, l.pathN);
    TypeId et = here;
    if (p.kind == PK::Elem) {
      TypeId at = typeAt(bl.ty, p.path, p.pathN);
      et = types[at].kind == TyKind::Array ? types[at].inner : at;
    }
    if (arith) {
      if (!overload::similar(types, unqual(T), unqual(et))) return 0;
      out = p;
      return 1;
    }
    auto scalar = [&](TypeId u) { return types[u].kind != TyKind::Class && types[u].kind != TyKind::Array; };
    auto alive = [&](const Loc& q) {
      int v = viewLife(q);
      if (v == 2) {
        viewNope("the pointer argument points to a subobject, whose storage was not reused, of an object part of whose storage a placement new-expression reused, which may or may not be within its lifetime ([basic.life]/2)");
        return -1;
      }
      return v == 0 ? 1 : 0;
    };
    // S76: the start of storage an allocation function call returned holding objects, which S68 reads by each use's type
    if (bl.call && l.pathN == 0) {
      Loc q = l;
      if (findStart(bl.ty, q, unqual(T), false) || (scalar(T) && findStart(bl.ty, q, T, true))) {
        int v = alive(q);
        if (v == 1) out = p;
        return v;
      }
      return 0;
    }
    if (unqual(here) == unqual(T) || (scalar(here) && scalar(T) && typeAccess(T, here) == TypeAccess::Value)) {
      int v = alive(l);
      if (v == 1) out = p;
      return v;
    }
    Vec<Loc> ic;
    interconvertibleAll(bl.ty, l, ic);
    int found = 0;
    for (u32 i = 0; i < ic.n; i++)
      if (unqual(typeAt(bl.ty, ic[i].path, ic[i].pathN)) == unqual(T)) {
        found = alive(ic[i]);
        if (found == 1) out = addrOf(ic[i]);
        break;
      }
    free(ic.p);
    return found;
  }
  // S76 (reprStop in Machine.lean): a read of a value implicit object creation by a call of a non-allocating form did not know.
  // S84 (reprStopMsg): `wide`, the bytes held the extra bits of a bit-field wider than its type after a store (Cell::reprWide).
  bool reprStop(bool copy, bool wide = false) {
    char m[700];
    if (wide)
      snprintf(m, sizeof m, "a read of %s that implicit object creation by a call of a non-allocating form created over the extra bits of a bit-field wider than its type after a store to it, which the draft gives no value (Clang writes zero bits, GCC keeps them), with no value written since, is not in the reference yet",
               copy ? "an object of class type with a subobject" : "an object");
    else
      snprintf(m, sizeof m, "a read of %s that implicit object creation by a call of a non-allocating form created over bytes whose values the machine does not know (padding, the bytes of a pointer or a bit-field, storage of an object whose lifetime ended, or an object of a class type), with no value written since, is not in the reference yet",
               copy ? "an object of class type with a subobject" : "an object");
    return stop("not in the reference yet", m);
  }
  bool viewNope(const char* what) {
    char m[600];
    snprintf(m, sizeof m, "implicit object creation by a call of the non-allocating operator new(std::size_t, void*) or operator new[](std::size_t, void*), where %s, is not in the reference yet", what);
    return stop("not in the reference yet", m);
  }
  // viewChoose: 1 with `out` where the empty set was chosen, 0 where objects were created in `a`, -1 on a stop or undefined
  // behavior.
  int viewChoose(u32 a, TypeId ty, bool arith, Ptr& out) {
    if (!allocs[a].view) return 0;
    Ptr p = allocs[a].viewPtr;
    TypeId T = unqual(ty);
    int vt = viewTarget(p, T, arith, out);
    if (vt < 0) return -1;
    if (vt == 1) {
      allocs[a].viewDone = true;
      return 1;
    }
    u64 n = allocs[a].callN;
    u64 sz = sizeOf(T), algn = alignOf(T);
    char m[600];
    if (sz == 0 || sz > n) {
      snprintf(m, sizeof m, "an operation through a type of %llu bytes on the pointer a call of a non-allocating form returned for a region of %llu bytes, in which implicit object creation creates no object of that type, while the object the pointer argument points to does not give the operation defined behavior: no set of implicitly created objects gives the program defined behavior",
               static_cast<unsigned long long>(sz), static_cast<unsigned long long>(n));
      ub("[intro.object]/13, /14", m);
      return -1;
    }
    if (!createsAlive(T)) {
      if (types[T].kind == TyKind::Class && !arith) {
        const ClassLayout* c = L.cls(types[T].cls);
        if (!(c && c->implicitLifetime && !c->dynamic)) {
          ub("[intro.object]/13, [basic.lval]/11", "an access, member access or member function call through a glvalue of a class that is not an implicit-lifetime class on the pointer a call of a non-allocating form returned, where the object its pointer argument points to is not of that class: implicit object creation creates no object of the class there");
          return -1;
        }
      }
      viewNope("an object some of whose subobjects are not of implicit-lifetime types, or an array of a class that is not an implicit-lifetime class for pointer arithmetic, is wanted");
      return -1;
    }
    // S76: the region of the storage root `r` from offset `s` (viewChoose in Machine.lean, MODEL.md 9.1's S76 [D])
    u32 r = allocs[a].region != NONE ? allocs[a].region : a;
    u64 s = allocs[a].region != NONE ? allocs[a].regionOff : 0;
    if (allocs[r].reuses != NONE || allocs[r].reusedBy != NONE) {
      viewNope("the storage is that of an allocation function call a placement new-expression reused at its start (S68)");
      return -1;
    }
    if (allocs[r].isConst && !allocs[r].constNew) {
      ub("[basic.life]/12, [intro.object]/13", "implicit object creation by a call of a non-allocating form within the storage of a const complete object with static or automatic storage duration, where the object the pointer argument points to does not give the operation defined behavior");
      return -1;
    }
    if (allocs[r].isConst) {
      viewNope("the storage is that of a const object a placement new-expression created");
      return -1;
    }
    Vec<u32> fam;
    rootFamily(r, fam);
    int res = -1;
    Vec<RegionObj> all;
    Vec<FamPart> parts;
    Vec<RegionObj> firstAll;
    Vec<FamPart> firstParts;
    auto prefix = [](const u32* x, u32 xn, const u32* y, u32 yn) {
      if (xn > yn) return false;
      for (u32 j = 0; j < xn; j++)
        if (x[j] != y[j]) return false;
      return true;
    };
    auto isUCharArr = [&](TypeId t0) {
      TypeId u = unqual(t0);
      return types[u].kind == TyKind::Array && types.isBasic(unqual(types[u].inner), Basic::UChar);
    };
    auto locOf = [&](u32 x, const RegionObj& o) {
      Loc l;
      l.alloc = x;
      l.pathN = o.pathN;
      for (u32 k = 0; k < o.pathN; k++) l.path[k] = o.path[k];
      return l;
    };
    do {
      bool bad = false;
      for (u32 i = 0; i < fam.n && !bad; i++)
        if (allocs[fam[i]].isConst) bad = true;
      if (bad) {
        viewNope("part of the storage is that of a const object a placement new-expression created");
        break;
      }
      // the arrays of unsigned char within their lifetime the first created object fits in ([intro.object]/3)
      if (!familyOverlap(fam, s, s + sz, firstAll, firstParts)) break;
      u64 hi = 0;
      bool anyProv = false;
      for (u32 pi = 0; pi < firstParts.n && !bad; pi++) {
        u32 x = firstParts[pi].x;
        for (u32 jj = firstParts[pi].from; jj < firstParts[pi].from + firstParts[pi].n && !bad; jj++) {
          const RegionObj& o = firstAll[jj];
          if (!(isUCharArr(o.ty) && o.off <= s && s + sz <= o.off + o.size)) continue;
          const Alloc& xl = allocs[x];
          if (!xl.live || xl.isConst || (xl.call && !callUCharArray(xl)) || xl.reuses != NONE || xl.reusedBy != NONE) {
            viewNope("the array of unsigned char is not an object within its lifetime that is not const, or is in storage an allocation function returned holding other objects");
            bad = true;
            break;
          }
          Loc l = locOf(x, o);
          bool b2 = false;
          for (u32 k = 0; k < l.pathN && !b2; k++) b2 = unionAt(l, k);
          // S76: elements whose lifetime a reuse ended (Alloc::reused) no longer stop; those a destructor or pseudo-destructor call
          // ended do
          for (u32 ei = xl.ended; ei != NONE && !b2; ei = endedEntries[ei].next) {
            const StateEntry& e = endedEntries[ei];
            if (!prefix(l.path, l.pathN, statePaths.p + e.pathFrom, e.pathN)) continue;
            b2 = !listHas(xl.reused, statePaths.p + e.pathFrom, e.pathN, false);
          }
          for (u32 k = 0; k <= l.pathN && !b2; k++) {
            CState st;
            if (stateEntry(x, l.path, k, st) && st != CState::Constructed) b2 = true;
          }
          if (b2) {
            viewNope("the array of unsigned char is within a union, under construction or destruction, or some of its elements ended their lifetimes");
            bad = true;
            break;
          }
          if (!anyProv || o.off + o.size < hi) hi = o.off + o.size;
          anyProv = true;
        }
      }
      if (bad) break;
      u64 cnt = anyProv ? (n < hi - s ? n : hi - s) / sz : n / sz;
      char m2[600];
      u64 base = storageBaseAlign(allocs[r]);
      int ac = alignCase(base, algn, s);
      if (ac == 1) {
        snprintf(m2, sizeof m2, "an operation through a type whose alignment requirement (%llu bytes) the start of the region of a non-allocating call does not meet (at offset %llu of storage aligned to %llu bytes): no object of the type can be created there",
                 static_cast<unsigned long long>(algn), static_cast<unsigned long long>(s), static_cast<unsigned long long>(base));
        ub("[basic.align]/1, [intro.object]/13", m2);
        break;
      }
      if (ac == 2) {
        snprintf(m2, sizeof m2, "the region's start meets the alignment requirement of the type (%llu bytes) only if the complete object is placed at an address the policy does not guarantee", static_cast<unsigned long long>(algn));
        viewNope(m2);
        break;
      }
      // [intro.object]/2, [basic.life]/9: an object of the type whose storage is exactly the first created object's
      u32 nc = 0;
      Loc kl;
      for (u32 i = 0; i < fam.n && !bad; i++) {
        u32 x = fam[i];
        Vec<RegionObj> qs;
        Loc l;
        l.alloc = x;
        l.pathN = 0;
        const char* why = "";
        u64 xb = allocs[x].region != NONE ? allocs[x].regionOff : 0;
        if (!exactObjs(s, s + sz, T, false, l, allocs[x].ty, xb, WalkPart{}, qs, why, 1000)) {
          viewNope(why);
          bad = true;
        }
        familyPaths(x, qs, 0);   // S73
        for (u32 jj = 0; !bad && jj < qs.n; jj++) {
          Loc ql = locOf(x, qs[jj]);
          bool cand = ql.pathN == 0;
          if (!cand) {
            Loc pre = ql;
            pre.pathN--;
            bool within = !endedAlong(pre);
            const Alloc& xa = allocs[x];
            for (u32 k = 0; within && k + 1 < ql.pathN; k++) {
              if (!unionAt(ql, k)) continue;
              const Cell& c = cells[xa.cellFrom + cellIndex(xa.ty, ql.path, k)];
              within = c.init && c.v.i == ql.path[k];
            }
            CState st;
            if (within && stateOf(pre, st)) within = st == CState::Constructed;
            cand = within;
          }
          if (cand) {
            if (nc == 0) kl = ql;
            nc++;
          }
        }
        free(qs.p);
      }
      if (bad) break;
      if (nc > 1) {
        viewNope("two objects of the type, whose storage is exactly that of the object created at the region's start, could each be the one it becomes or transparently replaces");
        break;
      }
      bool keep = nc == 1;
      if (keep && cnt > 1) {
        viewNope("an object of the type whose storage is exactly that of the object created at the region's start, which it would become or transparently replace ([intro.object]/2, [basic.life]/9), is there, with room for more created objects after it");
        break;
      }
      if (keep) {
        bool u = false;
        for (u32 k = 0; k < kl.pathN && !u; k++) u = unionAt(kl, k);
        if (u) {
          viewNope("a member of a union of the type, whose storage is exactly that of the object created at the region's start, is there, which it would become, making it active (implicit object creation begins no union member's lifetime, MODEL.md 9.4's S69 [I])");
          break;
        }
      }
      u64 e = s + cnt * sz;
      bool nest = true;
      u64 ns = s, ne = e;
      if (keep && kl.pathN != 0) {
        if (allocs[kl.alloc].region != NONE) {
          ns = allocs[kl.alloc].regionOff;
          ne = allocs[kl.alloc].regionOff + sizeOf(allocs[kl.alloc].ty);
        } else {
          nest = false;
        }
      } else if (keep && allocs[kl.alloc].region != NONE) {
        ns = allocs[kl.alloc].regionOff;
        ne = allocs[kl.alloc].regionOff + sizeOf(allocs[kl.alloc].ty);
      }
      if (!familyOverlap(fam, s, e, all, parts)) break;
      // the arrays of unsigned char providing storage, as endOverlapping keeps them
      auto provider = [&](u32 x, const RegionObj& p0) {
        return nest && isUCharArr(p0.ty) && p0.off <= ns && ne <= p0.off + p0.size && !(keep && kl.alloc == x);
      };
      auto survives = [&](u32 x, const RegionObj& o) {
        if (keep && kl.alloc == x && (prefix(o.path, o.pathN, kl.path, kl.pathN) || prefix(kl.path, kl.pathN, o.path, o.pathN)))
          return true;
        for (u32 pi = 0; pi < parts.n; pi++) {
          if (parts[pi].x != x) continue;
          for (u32 jj = parts[pi].from; jj < parts[pi].from + parts[pi].n; jj++)
            if (provider(x, all[jj]) && prefix(o.path, o.pathN, all[jj].path, all[jj].pathN)) return true;
        }
        return false;
      };
      auto provElem = [&](u32 x, const RegionObj& o) {
        for (u32 pi = 0; pi < parts.n; pi++) {
          if (parts[pi].x != x) continue;
          for (u32 jj = parts[pi].from; jj < parts[pi].from + parts[pi].n; jj++)
            if (provider(x, all[jj]) && o.pathN == all[jj].pathN + 1 && prefix(all[jj].path, all[jj].pathN, o.path, o.pathN)) return true;
        }
        return false;
      };
      for (u32 pi = 0; pi < parts.n && !bad; pi++) {
        u32 x = parts[pi].x;
        for (u32 jj = parts[pi].from; jj < parts[pi].from + parts[pi].n && !bad; jj++) {
          const RegionObj& o = all[jj];
          if (survives(x, o)) continue;
          Loc l = locOf(x, o);
          CState st;
          if (stateOf(l, st) && underway(st)) {
            viewNope("an object under construction or destruction occupies part of the region");
            bad = true;
            break;
          }
          bool u = types[o.ty].kind == TyKind::Class && L.cls(types[o.ty].cls) && L.cls(types[o.ty].cls)->isUnion;
          for (u32 k = 0; k < l.pathN && !u; k++) u = unionAt(l, k);
          if (u) {
            viewNope("the created objects would end the lifetime of a union or of an object within one");
            bad = true;
            break;
          }
          if (o.off >= s + sz && !provElem(x, o)) {
            viewNope("the maximal array of the type would end the lifetime of an object outside the storage of its first element that a set of fewer implicitly created objects keeps");
            bad = true;
            break;
          }
        }
      }
      if (bad) break;
      int st = bytesState(all, parts, s, e);
      // S80: the region's bytes before the reuse, from which the created objects of a scalar type get their values (createdCell;
      // before S80 Cell::repr for every case 2 of bytesState)
      // S81: with the bits of bit-fields and the root's padding state before the reuse, and for an object of a class type each
      // scalar subobject's (createdOf; before S81 regionBytes, padding and bit-fields opaque, and a class's cells S76's mark)
      Vec<Cell> made;
      repr::Basic_ rb;
      bool decodes = st == 2 && (repr::reprBasic(types, L, T, rb.b) || types[T].kind == TyKind::Class);
      if (decodes) {
        createdOf(T, all, parts, fam, r, s, keep ? 1 : cnt, made);
        // S84: the cells over the extra bits of a wide bit-field after a store (markWideOf, Cell::reprWide)
        markWideOf(T, fam, r, s, keep ? 1 : cnt, made);
      }
      // S84: the created objects' padding states from the storage's bits before the creation (createdPadsOf; before S84 not known)
      Vec<PadRun> runs;
      u64 plo = 0, phi = 0;
      if (keep) subRange(kl, plo, phi);
      createdPadsOf(T, all, parts, fam, r, s, plo, keep ? 1 : cnt, runs);
      if (!endOverlapping(r, s, e, keep ? &kl : nullptr, nest, ns, ne)) {
        free(made.p);
        free(runs.p);
        break;
      }
      if (keep) {
        // the object the call creates there becomes or transparently replaces the one there (S62's reuse at its place, without
        // reuseAt's writes)
        Alloc& xa = allocs[kl.alloc];
        u32 ci = cellIndex(xa.ty, kl.path, kl.pathN);
        u32 cn = L.cellCount(types, T);
        for (u32 jj = 0; jj < cn; jj++) cells[xa.cellFrom + ci + jj] = decodes && jj < made.n ? made[jj] : Cell{false, Val(), st != 1, st == 2};
        free(made.p);
        dropAtOrBelow(&xa.states, stateEntries, kl);
        dropAtOrBelow(&xa.ended, endedEntries, kl);
        dropAtOrBelow(&xa.vacant, endedEntries, kl);
        dropAtOrBelow(&xa.reused, endedEntries, kl);
        dropAtOrBelow(&xa.partly, endedEntries, kl);
        dropAtOrBelow(&xa.unbegun, endedEntries, kl);
        if (kl.pathN == 0) {
          xa.isConst = false;
          xa.constNew = false;
        }
        out = addrOf(kl);
        allocs[a].viewPtr = out;
        allocs[a].viewDone = true;
        // S81: the created object's padding, its storage's contents, which the machine does not keep: not known; S84: each padding
        // byte's state from the storage's bits before the creation (createdPadsOf), the others not known
        setPads(kl.alloc, plo, phi, repr::Pad::Opaque);
        for (u32 i = 0; i < runs.n; i++) setPads(kl.alloc, runs[i].lo, runs[i].hi, runs[i].p);
        free(runs.p);
        res = 1;
        break;
      }
      TypeId aty = types.array(false, T, static_cast<u32>(cnt));
      Vec<TypeId> tys;
      L.cellTypes(types, aty, tys);
      Alloc& x = allocs[a];
      x.ty = aty;
      x.cellFrom = cells.n;
      x.cellN = tys.n;
      for (u32 i = 0; i < tys.n; i++)
        cells.push(decodes && i < made.n ? made[i] : Cell{false, Val(), st != 1, st == 2});
      free(tys.p);
      free(made.p);
      L.cellBits(types, aty, 0, cellW, cellLoc);
      x.noObj = false;
      x.implicit = true;
      x.view = false;
      // S84: the created objects' padding states, by `a`'s own offsets (a region allocation's, padKnown; before S84 not known)
      for (u32 i = 0; i < runs.n; i++) setPads(a, runs[i].lo, runs[i].hi, runs[i].p);
      free(runs.p);
      res = 0;
    } while (false);
    free(fam.p);
    free(all.p);
    free(parts.p);
    free(firstAll.p);
    free(firstParts.p);
    return res;
  }
  // viewLoc: 1 with `out` the location of what the pointer argument points to where the empty set was chosen, 0 otherwise.
  int viewLoc(const Loc& l, TypeId ty, Loc& out) {
    if (l.pathN != 0 || l.alloc >= allocs.n || !allocs[l.alloc].view || !allocs[l.alloc].live) return 0;
    Ptr q;
    if (allocs[l.alloc].viewDone) q = allocs[l.alloc].viewPtr;
    else {
      int r = viewChoose(l.alloc, ty, false, q);
      if (r <= 0) return r;
    }
    if (!objectPath(q, out)) return 0;
    return 1;
  }
  // commitView in Machine.lean (S70): a placement argument pointing to the start of a non-allocating call's region before the
  // choice: the empty set, its pointer argument.
  Ptr commitView(const Ptr& p) {
    if (p.kind == PK::Whole && !p.past && p.pathN == 0 && p.alloc < allocs.n && allocs[p.alloc].view) {
      allocs[p.alloc].viewDone = true;
      return allocs[p.alloc].viewPtr;
    }
    return p;
  }
  bool resolveAt(Loc& l, TypeId ty) {
    Loc v;
    int r = viewLoc(l, ty, v);
    if (r < 0) return false;
    if (r == 1) l = v;
    return resolveAt0(l, ty);
  }
  bool resolveAt0(Loc& l, TypeId ty) {
    if (l.pathN != 0 || l.alloc >= allocs.n || !allocs[l.alloc].call) return true;
    u32 a = curAlloc(l.alloc);
    l.alloc = a;
    if (!allocs[a].live) return true;
    TypeId T = unqual(ty);
    if (allocs[a].noObj) {
      if (!implicitChoose(a, ty, false)) return false;
      l.pathN = 1;
      l.path[0] = 0;
      return true;
    }
    TypeId root = allocs[a].ty;
    if (unqual(root) == T) return true;
    Loc f = l;
    if (types[root].kind == TyKind::Array) {
      f.pathN = 1;
      f.path[0] = 0;
    }
    // S73: the objects at the start a pointer to it can point to (startObjs, which begins with the former list: the object, an
    // array's first element and the objects pointer-interconvertible with that)
    // S84: only objects within the active members of the unions on their paths (activeAlong)
    Loc g = l;
    if (findStart(root, g, T, false, false, false, true)) {
      l = g;
      return true;
    }
    // S70: else a scalar object there type-accessible through the glvalue by its value ([basic.lval]/11, typeAccess)
    g = l;
    if (findStart(root, g, T, true, false, false, true)) {
      l = g;
      return true;
    }
    if (unrelatedAt(typeAt(root, f.path, f.pathN), T))
      return ub("[basic.lval]/11, [basic.life]/8", "an access, member access or member function call through a glvalue of a type that no object at the start of the storage an allocation function returned is type-accessible through: whatever objects implicit object creation created there, none of such a type is within its lifetime at that address ([intro.object]/9, /13)");
    // S71: the choice revised (implicitRevise)
    bool done;
    if (!implicitRevise(a, ty, false, done)) return false;
    if (done) {
      l.alloc = a;
      l.pathN = 1;
      l.path[0] = 0;
      return true;
    }
    // S73: undefined where no set of implicitly created objects with an object type-accessible through the glvalue at the start
    // keeps the earlier operations defined (kEmpty; MODEL.md 9.4's S73 [I])
    {
      TypeId H;
      u64 need;
      bool hAccess;
      startUse(allocs[a], typeAt(root, f.path, f.pathN), H, need, hAccess);
      if (kEmpty(true, hAccess, H, need, T))
        return ub("[intro.object]/10, /13, [basic.lval]/11, [expr.add]/4", "an access through a glvalue of a type no object at the start of the storage an allocation function returned can be type-accessible through, given the earlier operations: the object they used there is neither nested within such an object nor contains it, or is not an element of an array of as many elements as they used");
    }
    // S80: through char or unsigned char, the object at the start, whose representation's byte 0 a read reads (reprRead; a
    // modification stops); before S80 a stop
    if (accessChar(types, T)) {
      l = f;
      return true;
    }
    if (const char* w = reviseCase(allocs[a], typeAt(root, f.path, f.pathN)))
      return reviseStop("an access through a glvalue of another type than the objects implicit object creation created at the start of the storage an allocation function returned,", w);
    return stop("not in the reference yet", "an access through a glvalue of another type than the object at the start of the storage an allocation function returned, which implicit object creation or a placement new-expression created there, where an object of that type may be within its lifetime there ([intro.object]/13, [basic.lval]/11), is not in the reference yet");
  }
  // implicitActive in Machine.lean (S68): an access (`read`, else a modification) or a member function call at `l` through a
  // member of a union in storage whose objects implicit object creation created, before any member of it was made active:
  // whether implicit object creation creates a union with an active member is unclear ([intro.object]/13, [basic.life]/2;
  // docs/UNCLEAR.md): a read of a scalar other than unsigned char undefined under both readings; S69: anything else undefined
  // too, implicit object creation beginning the lifetime of no union member (the reading decided).
  bool implicitActive(const Loc& l, bool read) {
    if (l.alloc >= allocs.n || !allocs[l.alloc].implicit) return true;
    const Alloc& a = allocs[l.alloc];
    for (u32 i = 0; i < l.pathN; i++) {
      if (!unionAt(l, i)) continue;
      if (!cells[a.cellFrom + cellIndex(a.ty, l.path, i)].indet) continue;
      TypeId t = unqual(typeAt(a.ty, l.path, l.pathN));
      bool scalar = types[t].kind != TyKind::Class && types[t].kind != TyKind::Array;
      if (read && scalar && t != types.basic(Basic::UChar))
        return ub("[basic.life]/8, [basic.indet]/2", "a read of a member of a union implicit object creation created before an assignment made one of its members active: none is active ([basic.life]/2), or the member read has an indeterminate value ([intro.object]/13, [basic.indet]/1)");
      // S69 (MODEL.md 9.4's S69 [I], decided): implicit object creation begins the lifetime of no union member ([basic.life]/2)
      return ub("[basic.life]/2, /7, /8", "an access to, or a member function call for, a member of a union implicit object creation created, before an assignment or a placement new-expression made one of its members active: implicit object creation begins the lifetime of no union member ([basic.life]/2; [intro.object]/13), so none is within its lifetime");
    }
    return true;
  }

  // [basic.life]/7, [basic.compound]/6: access outside the lifetime is undefined.
  // S67 (noObjStop in Machine.lean): an operation on storage an allocation function call returned that holds no object,
  // whose objects implicit object creation chooses ([intro.object]/13, /14, /16): a stop, never undefined.
  bool noObjStop() {
    return stop("not in the reference yet", "an access to, or a conversion or arithmetic of a pointer into, storage an allocation function returned that holds no object a new-expression created, whose objects implicit object creation chooses ([intro.object]/13, /14, /16), is not in the reference yet");
  }
  bool live(u32 a) {
    if (a >= allocs.n) return internal("bad allocation");
    // S71: the array an allocation function call's object is the first element of ends with that storage (Alloc::aroundOf)
    if (!allocs[a].live && allocs[a].aroundOf != NONE) a = allocs[a].aroundOf;
    // S69: a region allocation ends with its storage root's storage, whose kind the message names (liveAlloc)
    if (!allocs[a].live && allocs[a].region != NONE) {
      const Alloc& r = allocs[allocs[a].region];
      if (r.callFreed)
        return ub("[basic.compound]/6, [basic.life]/8", "use of an object whose storage a call of a deallocation function deallocated ([basic.stc.dynamic.deallocation]/5): a pointer value into it is not valid in the context of a later evaluation");
      if (r.dynamic)
        return ub("[basic.compound]/6, [basic.life]/8", "use of an object whose storage a delete-expression deallocated ([basic.stc.dynamic.deallocation]/5): a pointer value into it is not valid in the context of a later evaluation");
      return ub("[basic.life]", "use of an object outside its lifetime");
    }
    if (!allocs[a].live) {
      // S68: storage a placement new-expression reused for an object of another type after the lifetime of the object
      // there ended (liveAlloc in Machine.lean)
      if (allocs[a].reusedBy != NONE) {
        if (!allocs[curAlloc(a)].callFreed)
          return ub("[basic.life]/7, /8", "use of an object whose storage a placement new-expression reused for an object of another type after its lifetime ended: a pointer or glvalue to it does not refer to the new object, which does not transparently replace it ([basic.life]/9, /10)");
        return ub("[basic.compound]/6, [basic.life]/8", "use of an object whose storage a call of a deallocation function deallocated ([basic.stc.dynamic.deallocation]/5): a pointer value into it is not valid in the context of a later evaluation");
      }
      // S67: storage a deallocation function called by its operator-function-id deallocated
      if (allocs[a].callFreed)
        return ub("[basic.compound]/6, [basic.life]/8", "use of an object whose storage a call of a deallocation function deallocated ([basic.stc.dynamic.deallocation]/5): a pointer value into it is not valid in the context of a later evaluation");
      // S63: storage a delete-expression deallocated ([basic.compound]/6, liveAlloc in Machine.lean)
      if (allocs[a].dynamic)
        return ub("[basic.compound]/6, [basic.life]/8", "use of an object whose storage a delete-expression deallocated ([basic.stc.dynamic.deallocation]/5): a pointer value into it is not valid in the context of a later evaluation");
      return ub("[basic.life]", "use of an object outside its lifetime");
    }
    // S67: storage an allocation function call returned that holds no object
    if (allocs[a].noObj) return noObjStop();
    return true;
  }
  // Lvalue-to-rvalue conversion of the object at `l`, of type `ty` ([conv.lval]/3). For a
  // class the copy is memberwise ([class.copy.ctor]/15, [class.copy.assign]/12), so each
  // scalar is read; an erroneous value is erroneous behavior ([basic.indet]/2) except in an
  // unsigned char, which carries it, and a std::nullptr_t is not read.
  // unspecObj in Machine.lean (S56): the unspecified object of type `t` the reference `o` is treated as binding to, one per
  // reference; not in the reference yet for a class with a virtual base class.
  bool unspecObj(const Obj& o, TypeId t, u32& a) {
    for (u32 i = 0; i < cunspec.n; i++)
      if (cunspec[i].o == o) {
        a = cunspec[i].alloc;
        return true;
      }
    if (types[t].kind == TyKind::Class) {
      const ClassLayout* c = L.cls(types[t].cls);
      if (c && c->vbasesN > 0)
        return notConst(NotConst::NotYet, "the unspecified object of a class with a virtual base class that a reference not usable in constant expressions is treated as binding to");
    }
    a = allocRaw(t, false);
    cunspec.push(Unspec{o, a});
    return true;
  }
  bool readAt(const Loc& l0, TypeId ty, Val& v) {
    // S68: the object at the start of storage an allocation function call returned, by the type of the glvalue
    Loc l = l0;
    if (!resolveAt(l, ty)) return false;
    if (!live(l.alloc)) return false;
    // [expr.const.core]/9 (S56): a reference not usable in constant expressions whose lifetime did not begin within the
    // evaluation is treated as binding to an unspecified object (unspecObj); its value is that object's address
    if (cq && l.pathN == 0 && types[allocs[l.alloc].ty].kind == TyKind::Ref) {
      const Outside* o = outsideOf(l.alloc);
      if (o && !o->usable) {
        Obj ro = o->o;
        u32 ua;
        if (!unspecObj(ro, types[allocs[l.alloc].ty].inner, ua)) return false;
        Ptr p;
        p.kind = PK::Whole;
        p.alloc = ua;
        p.pathN = 0;
        p.past = false;
        v = ptrVal(p);
        return true;
      }
    }
    // [expr.const.core]/2: except a glvalue of type std::nullptr_t (S52, the constant mode)
    // S65: and a copy of an object of class type without scalars, which reads none (Consts.copyOf)
    if (cq && !types.isBasic(ty, Basic::NullptrT) &&
        !(types[ty].kind == TyKind::Class && prog.layouts.cellCount(types, ty) == 0) && !constRead(l))
      return false;
    if (!checkAccess(l, ty) || !checkActive(l) || !checkEnded(l)) return false;
    // S80: through char or unsigned char, an object of another type's representation (reprRead)
    if (reprWanted(ty, typeAt(allocs[l.alloc].ty, l.path, l.pathN))) return reprRead(l, ty, false, v);
    const Alloc& a = allocs[l.alloc];
    u32 idx = cellIndex(a.ty, l.path, l.pathN);
    if (types.isBasic(ty, Basic::NullptrT)) {   // the result is a null pointer constant
      v = ptrVal(Ptr());
      return true;
    }
    if (types[ty].kind == TyKind::Class) {
      // semantic analysis copies an object of a polymorphic class member by member, never by its cells
      const ClassLayout* cl = L.cls(types[ty].cls);
      if (cl && cl->dynamic) return internal("a copy of the cells of an object of a polymorphic class");
      Vec<TypeId> tys;
      L.cellTypes(types, ty, tys);
      v = Val();
      v.kind = VK::Obj;
      v.objFrom = objCells.n;
      v.objN = tys.n;
      bool good = true;
      Vec<u8> variant;
      L.cellVariant(types, ty, variant);
      // S71: a copy of an object with a subobject with scalars whose lifetime implicit object creation did not begin
      for (u32 i = allocs[l.alloc].unbegun; i != NONE; i = endedEntries[i].next) {
        const StateEntry& e = endedEntries[i];
        if (e.pathN <= l.pathN || e.pathN > kMaxPath) continue;
        bool same = true;
        for (u32 j = 0; j < l.pathN && same; j++) same = statePaths[e.pathFrom + j] == l.path[j];
        u32 qp[kMaxPath];
        for (u32 j = 0; j < e.pathN; j++) qp[j] = statePaths[e.pathFrom + j];
        if (same && L.cellCount(types, typeAt(allocs[l.alloc].ty, qp, e.pathN)) > 0) {
          free(variant.p);
          free(tys.p);
          return ub("[basic.life]/8", "a copy of an object of class type reads a subobject, not of an implicit-lifetime type, whose lifetime implicit object creation did not begin ([intro.object]/13's note)");
        }
      }
      // S69: a copy of an object part of whose storage another object reused (Alloc::reused below it)
      for (u32 i = allocs[l.alloc].reused; i != NONE; i = endedEntries[i].next) {
        const StateEntry& e = endedEntries[i];
        if (e.pathN <= l.pathN) continue;
        bool same = true;
        for (u32 j = 0; j < l.pathN && same; j++) same = statePaths[e.pathFrom + j] == l.path[j];
        if (same) {
          free(variant.p);
          free(tys.p);
          return stop("not in the reference yet", "a copy of an object of class type part of whose storage a placement new-expression reused for another object is not in the reference yet");
        }
      }
      // S76: a member whose value implicit object creation did not know (Alloc.repr in Machine.lean); S84: naming the extra bits
      // of a wide bit-field after a store where one such member's bytes held them (Cell::reprWide)
      {
        bool anyRepr = false, anyWide = false;
        for (u32 k = 0; k < tys.n; k++) {
          const Cell& c = cells[allocs[l.alloc].cellFrom + idx + k];
          if (c.indet && c.repr) {
            anyRepr = true;
            anyWide = anyWide || c.reprWide;
          }
        }
        if (anyRepr) {
          free(variant.p);
          free(tys.p);
          return reprStop(true, anyWide);
        }
      }
      // S72: indeterminate values (Alloc.indet) are copied memberwise too (copyCells in Machine.lean; S62 to S71 stopped):
      // carried by an unsigned ordinary character type or a union's object representation, undefined in another scalar
      for (u32 k = 0; k < tys.n && good; k++) {
        reads.push(key(l.alloc, idx + k));
        Cell c = cells[allocs[l.alloc].cellFrom + idx + k];
        if (c.indet) {
          if (types.isBasic(tys[k], Basic::NullptrT)) c = Cell{true, ptrVal(Ptr())};
          else if (ucharLike(tys[k]) || (k < variant.n && variant[k])) c = Cell{false, Val(), true};
          else good = ub("[basic.indet]/2", "a copy of an object of class type reads a member with an indeterminate value, memberwise ([class.copy.ctor]/15, [class.copy.assign]/12)");
          objCells.push(c);
          continue;
        }
        // S80: a bool with an invalid value representation, read memberwise ([conv.lval]/3.3; copyCells in Machine.lean)
        if (c.init && invalidBool(tys[k], c.v) && !(k < variant.n && variant[k])) {
          good = invalidBoolRead();
          objCells.push(c);
          continue;
        }
        if (!c.init && types.isBasic(tys[k], Basic::NullptrT)) c = Cell{true, ptrVal(Ptr())};
        // the copy of a union copies its object representation ([class.copy.ctor]/16,
        // [class.copy.assign]/13): a member that is not active carries no value
        else if (!c.init && !ucharLike(tys[k]) && !(k < variant.n && variant[k]))
          good = stop("erroneous", "read of an uninitialized object [basic.indet]/2");
        objCells.push(c);
      }
      free(variant.p);
      free(tys.p);
      // S88: with the padding states of its unions' bytes (unionPadsOf), which storeVal gives the destination
      if (good) unionPadsOf(l.alloc, ty, L.offsetOf(t, types, allocs[l.alloc].ty, l.path, l.pathN), v);
      return good;
    }
    reads.push(key(l.alloc, idx));
    const Cell& c = cells[a.cellFrom + idx];
    // S76: a value implicit object creation did not know (Alloc.repr in Machine.lean)
    if (c.indet && c.repr) return reprStop(false, c.reprWide);
    // S62: an indeterminate value of an object a placement new-expression created (Alloc.indet), also where a
    // zero-initialization before its initialization wrote the cell
    if (c.indet) {
      // S72: of an unsigned ordinary character type too: the uses [basic.indet]/2 allows are marked (TK::UCharValue,
      // readCarry), so this one is none of them (S71 stopped here for unsigned char)
      if (ucharLike(unqual(ty)))
        return ub("[basic.indet]/2", "read of an indeterminate value of unsigned char type where it is none of the uses that may produce one (the initialization of or assignment to an object of that type, an operand of a conditional, comma or cast to that type the use carries, a discarded-value expression): an integral promotion, another conversion, an operand of a built-in operator or a condition");
      // S68: an object implicit object creation created
      if (a.implicit) {
        return ub("[basic.indet]/2", "read of an indeterminate value: an object implicit object creation created in storage an allocation function returned ([intro.object]/13, [basic.indet]/1: dynamic storage duration) whose value no initialization or assignment wrote");
      }
      if (a.dynamic)
        return ub("[basic.indet]/2", "read of an indeterminate value: an object with dynamic storage duration a new-expression created ([expr.new]/10, [basic.indet]/1) whose initialization wrote no value");
      return ub("[basic.indet]/2", "read of an indeterminate value: an object a placement new-expression created ([expr.new]/10, [basic.indet]/1; MODEL.md 9.1 [I]) whose initialization wrote no value, or read before its initialization ([basic.life]/2)");
    }
    if (!c.init) {
      // a reference variable named in its own initializer, before its lifetime begins ([basic.life]/3, /5; before
      // S43 found by the declaration of the temporary it binds running first, MODEL.md 9.1)
      if (types[a.ty].kind == TyKind::Ref && l.pathN == 0)
        return ub("[basic.life]/3, /5", "a reference used before its initialization is complete");
      return stop("erroneous", "read of an uninitialized object [basic.indet]/2");
    }
    // S80: [conv.lval]/3.3: a bool whose byte implicit object creation gave a value no bool has (createdCells)
    if (invalidBool(typeAt(a.ty, l.path, l.pathN), c.v)) return invalidBoolRead();
    // S70: through the corresponding signed or unsigned type, or char or unsigned char on a narrow character type
    // ([basic.lval]/11, typeAccess), the value of the glvalue's type with the object's representation
    v = accessValue(typeAt(a.ty, l.path, l.pathN), ty, c.v);
    return true;
  }
  // S72 (readCarry in Machine.lean): lvalue-to-rvalue conversion of the object at `l` through a glvalue of the unsigned
  // ordinary character type `ty` where semantic analysis marked it (TK::UCharValue): an indeterminate or erroneous value is
  // no undefined or erroneous behavior there ([basic.indet]/2) and is carried as VK::Unset (before S72 readUChar, for the
  // right operand of a simple assignment only). The checks are readAt's.
  bool readCarry(const Loc& l0, TypeId ty, Val& v) {
    Loc l = l0;
    if (!resolveAt(l, ty)) return false;
    if (!live(l.alloc) || (cq && !constRead(l)) || !checkAccess(l, ty) || !checkActive(l) || !checkEnded(l)) return false;
    if (reprWanted(ty, typeAt(allocs[l.alloc].ty, l.path, l.pathN))) return reprRead(l, ty, true, v);   // S80, as readAt
    const Alloc& a = allocs[l.alloc];
    u32 idx = cellIndex(a.ty, l.path, l.pathN);
    reads.push(key(l.alloc, idx));
    const Cell& c = cells[a.cellFrom + idx];
    if (c.indet && c.repr) return reprStop(false, c.reprWide);   // S76
    v = Val();
    if (c.indet) {   // [basic.indet]/1: dynamic storage duration, also where a zero-initialization wrote the cell first
      v.kind = VK::Unset;
      v.i = 1;
      return true;
    }
    if (c.init) {
      v = accessValue(typeAt(a.ty, l.path, l.pathN), ty, c.v);   // S70, as readAt
      return true;
    }
    if (types[a.ty].kind == TyKind::Ref && l.pathN == 0) return ub("[basic.life]/3, /5", "a reference used before its initialization is complete");
    v.kind = VK::Unset;   // an erroneous value ([basic.indet]/1: automatic storage duration)
    v.i = 0;
    return true;
  }
  // S72 (Elab.ucharLike): an unsigned ordinary character type: unsigned char, and char where its underlying type is
  // unsigned char (MODEL.md 9.1 [I]); std::byte is outside the subset.
  bool ucharLike(TypeId ty) const {
    return types.isBasic(ty, Basic::UChar) || (types.isBasic(ty, Basic::Char) && !t.charSigned);
  }
  // S72 (unsetStop in Machine.lean): a use of an indeterminate or erroneous value of an unsigned ordinary character type that
  // [basic.indet]/2 does not allow.
  bool unsetStop(const Val& v) {
    if (v.i != 0)
      return ub("[basic.indet]/2", "use of an indeterminate value of unsigned char type other than to initialize or assign an object of that type, as the second or third operand of a conditional, the right operand of a comma, the operand of a cast to that type or a discarded-value expression");
    return stop("erroneous", "use of an erroneous value of unsigned char type [basic.indet]/2");
  }
  // Store a value in the object at `l`, which an initialization or assignment designates. S81 (storeVal in Machine.lean): a
  // class value with a union is a copy or a class prvalue's result, and the copy of a union copies its object representation
  // ([class.copy.ctor]/16, [class.copy.assign]/13), which the cells do not carry: the padding state of the object stored was not
  // known (S88: a value read from an object carries its unions' padding states, Val::pads). storeValRaw: without that, for the machine's zero steps (padMaybeZero).
  // S82 (hasWideField in Machine.lean): whether an object of type `ty` has a bit-field wider than its type among its subobjects.
  bool hasWideField(TypeId ty) const {
    Vec<TypeId> cts;
    Vec<u32> bw, bl;
    L.cellTypes(types, ty, cts);
    L.cellBits(types, ty, 0, bw, bl);
    bool any = false;
    for (u32 i = 0; i < bw.n && i < cts.n && !any; i++) any = bw[i] != 0 && L.valueWidth(t, types, cts[i], bw[i]) < bw[i];
    free(cts.p);
    free(bw.p);
    free(bl.p);
    return any;
  }
  bool storeVal(const Loc& l, const Val& v) {
    if (!storeValRaw(l, v)) return false;
    // S88: the objects nested within the union subobjects of a class value stored begin their lifetimes (beginNested)
    if (v.kind == VK::Obj) beginNested(l);
    if (v.kind != VK::Obj) {
      // S82: the extra bits of a bit-field wider than its type, padding bits, after a store to it: not known (MODEL.md 9.1's S82
      // [I]: the draft gives them no value; Clang writes zero bits, GCC keeps them)
      const Alloc& a = allocs[l.alloc];
      if (l.pathN > 0) {
        TypeId at = typeAt(a.ty, l.path, l.pathN - 1);
        if (types[at].kind == TyKind::Class) {
          const ClassLayout* c = L.cls(types[at].cls);
          u32 m = l.path[l.pathN - 1];
          if (c && m < c->membersN && L.width(*c, m) != 0) {
            u32 w = L.width(*c, m), vw = L.valueWidth(t, types, L.member(*c, m), w);
            if (vw < w) {
              u64 st = 8 * L.offsetOf(t, types, a.ty, l.path, l.pathN) + L.shift(*c, m);
              // S84: WideStore, not known, naming the case (before S84 Opaque)
              setPads(l.alloc, (st + vw) / 8, (st + w + 7) / 8, repr::Pad::WideStore);
            }
          }
        }
      }
      return true;
    }
    {
      Vec<u8> var;
      TypeId vt = typeAt(allocs[l.alloc].ty, l.path, l.pathN);
      L.cellVariant(types, vt, var);
      bool any = false;
      for (u32 i = 0; i < var.n; i++) any = any || var[i];
      free(var.p);
      // S82: and a copy of a class with a bit-field wider than its type, whose extra bits a store may or may not write; S84: those
      // extra bits WideStore, so that a read of an object created over them names the case
      bool variant = any;
      if (!any) any = hasWideField(vt);
      if (any) {
        u64 lo, hi;
        subRange(l, lo, hi);
        // S88 (storeVal in Machine.lean): a value read from an object carries its unions' padding states (Val::pads), which the
        // destination's unions' bytes take ([class.copy.ctor]/16, [class.copy.assign]/13); the class's own padding outside them
        // keeps the destination's (memberwise, [class.copy.ctor]/15, [class.copy.assign]/12, S81's [I]); without them as before
        if (v.pads)
          for (u32 k = 0; k < v.padN; k++) setPads(l.alloc, lo + objPads[v.padFrom + k].lo, lo + objPads[v.padFrom + k].hi, objPads[v.padFrom + k].p);
        else
          setPads(l.alloc, lo, hi, repr::Pad::Opaque);
        if (!variant || v.pads) wideExtras(l.alloc, vt, lo, 1000);
      }
    }
    return true;
  }
  // S84 (storeVal's walk by scalarParts in Machine.lean): the extra bits of each bit-field wider than its type among the subobjects
  // of the object of type `ty` at byte `off` of allocation `x` (not within a union) WideStore.
  void wideExtras(u32 x, TypeId ty, u64 off, u32 fuel) {
    if (fuel == 0) return;
    const Type& tt = types[ty];
    if (tt.kind == TyKind::Array) {
      u64 es = sizeOf(tt.inner);
      for (u32 k = 0; k < tt.bound; k++) wideExtras(x, tt.inner, off + k * es, fuel - 1);
      return;
    }
    if (tt.kind != TyKind::Class) return;
    const ClassLayout* c = L.cls(tt.cls);
    if (!c || c->isUnion) return;
    Vec<Kid> kids;
    classKids(*c, false, off, kids);
    for (u32 i = 0; i < kids.n; i++) {
      if (kids[i].part.k == PartK::Bits) {
        u32 w = kids[i].part.w, vw = L.valueWidth(t, types, kids[i].ty, w);
        if (vw < w) {
          u64 st = 8 * kids[i].off + kids[i].part.sh;
          setPads(x, (st + vw) / 8, (st + w + 7) / 8, repr::Pad::WideStore);
        }
      } else
        wideExtras(x, kids[i].ty, kids[i].off, fuel - 1);
    }
    free(kids.p);
  }
  bool storeValRaw(const Loc& l, const Val& v) {
    if (!live(l.alloc)) return false;
    const Alloc& a = allocs[l.alloc];
    u32 idx = cellIndex(a.ty, l.path, l.pathN);
    u32 n = v.kind == VK::Obj ? v.objN : 1;
    for (u32 k = 0; k < n; k++) writes.push(key(l.alloc, idx + k));
    u32 w = cellW[a.cellFrom + idx];
    if (v.kind == VK::Int && w != 0) {
      // a bit-field holds the value as its width gives it (bitValue in Machine.lean)
      Val b = v;
      b.i = L.bitValue(t, types, typeAt(a.ty, l.path, l.pathN), w, v.i);
      place(a.cellFrom + idx, b);
      return true;
    }
    place(a.cellFrom + idx, v);
    return true;
  }
  // The key of cell `i` of an allocation for [intro.execution]/10: its memory location, the
  // cell standing for a run of adjacent bit-fields of nonzero width ([intro.memory]/3).
  u64 key(u32 alloc, u32 i) const { return (static_cast<u64>(alloc) << 32) | cellLoc[allocs[alloc].cellFrom + i]; }
  // Assignment to the object at `l` through a glvalue of type `ty`.
  bool writeAt(const Loc& l0, TypeId ty, const Val& v) {
    // S68: as readAt
    Loc l = l0;
    if (!resolveAt(l, ty)) return false;
    if (!live(l.alloc)) return false;
    // [expr.const.core]/2: "a modification of an object ... unless it is applied to a non-volatile lvalue of literal type
    // that refers to a non-volatile object whose lifetime began within the evaluation of E" (S52, the constant mode)
    if (outsideOf(l.alloc)) return notConst(NotConst::Modification);
    // S56: the unspecified object a reference not usable is treated as binding to (S41's reading of the reference)
    if (isUnspec(l.alloc)) return notConst(NotConst::UnknownRef);
    if (!checkAccess(l, ty, true) || !checkActive(l, false) || !checkEnded(l)) return false;
    // [dcl.type.cv]/4: a modification of a const object during its lifetime ([expr.assign], [expr.post.incr],
    // [expr.pre.incr]); initialization is not one (storeVal)
    if (constInEffect(l)) return ub("[dcl.type.cv]/4", "modification of a const object during its lifetime");
    // S70: through the corresponding signed or unsigned type, or char or unsigned char on a narrow character type
    // ([basic.lval]/11, typeAccess), the value of the object's type with the representation of the value written
    return storeVal(l, accessValue(ty, typeAt(allocs[l.alloc].ty, l.path, l.pathN), v));
  }
  // Whether the object at the first `n` steps of `l` is a union.
  bool unionAt(const Loc& l, u32 n) const {
    TypeId at = typeAt(allocs[l.alloc].ty, l.path, n);
    if (types[at].kind != TyKind::Class) return false;
    const ClassLayout* c = L.cls(types[at].cls);
    return c && c->isUnion;
  }
  // The number of base class subobjects of the object at the first `n` steps of `l`, a class.
  u32 basesAt(const Loc& l, u32 n) const {
    TypeId at = typeAt(allocs[l.alloc].ty, l.path, n);
    if (types[at].kind != TyKind::Class) return 0;
    const ClassLayout* c = L.cls(types[at].cls);
    return c ? c->nbases : 0;
  }
  // The number of members of the class of the subobject at the first `n` steps of `l`'s path (NONE
  // for another type): after them come a most derived object's virtual base class subobjects.
  u32 membersAt(const Loc& l, u32 n) const {
    TypeId at = typeAt(allocs[l.alloc].ty, l.path, n);
    if (types[at].kind != TyKind::Class) return NONE;
    const ClassLayout* c = L.cls(types[at].cls);
    return c ? c->membersN : NONE;
  }
  // [class.union.general]/2: an access to a member of a union is to an object within its
  // lifetime only if the member is active ([basic.life]/8); reading the union's record of it is
  // part of the value computation (checkActive in Machine.lean).
  bool checkActive(const Loc& l, bool read = true) {
    if (!implicitActive(l, read)) return false;
    const Alloc& a = allocs[l.alloc];
    // [class.mem.general]/30: reading the common initial sequence of a struct member of a
    // standard-layout union through another struct member is allowed; not modelled, so such a
    // read stops at a limit rather than being reported as undefined
    auto structMember = [&](const ClassLayout* u, u64 j) {
      if (j >= u->membersN) return false;
      TypeId mt = L.member(*u, static_cast<u32>(j));
      if (types[mt].kind != TyKind::Class) return false;
      const ClassLayout* mc = L.cls(types[mt].cls);
      return mc && !mc->isUnion && mc->standardLayout;
    };
    for (u32 i = 0; i < l.pathN; i++) {
      if (!unionAt(l, i)) continue;
      u32 ti = cellIndex(a.ty, l.path, i);
      reads.push(key(l.alloc, ti));
      const Cell& c = cells[a.cellFrom + ti];
      if (!c.init) return ub("[basic.life]/8", "access to a member of a union that has no active member");
      if (c.v.i != l.path[i]) {
        const ClassLayout* u = L.cls(types[typeAt(a.ty, l.path, i)].cls);
        if (read && u->standardLayout && structMember(u, l.path[i]) && structMember(u, c.v.i) && l.pathN > i + 1)
          return stop("limit", "a read of the common initial sequence of union members is not modelled [class.mem.general]/30");
        return ub("[basic.life]/8", "access to a member of a union that is not its active member");
      }
    }
    return true;
  }
  // Begin the lifetime of member `k` of the union object at the first `n` steps of `l`, if it is
  // not active: its storage holds an object of the member's type without a value, and the
  // member active before, if any, is no longer within its lifetime ([basic.life]/2,
  // [class.union.general]/5).
  void setActive(const Loc& l, u32 n, u32 k, bool init = false) {
    const Alloc& a = allocs[l.alloc];
    u32 ti = cellIndex(a.ty, l.path, n);
    Cell& c = cells[a.cellFrom + ti];
    if (c.init && c.v.i == k) return;
    // S81: another member was active: the union's padding state not known (setActive in Machine.lean)
    bool switched = c.init && c.v.kind == VK::Int;
    u32 old = switched ? static_cast<u32>(c.v.i) : 0;
    // S87: the new member's padding bytes from the storage before the switch (memberPadsOf)
    Vec<PadRun> runs;
    if (switched && !init) memberPadsOf(l, n, k, runs);
    c = Cell{true, intVal(k)};
    u32 count = L.cellCount(types, typeAt(a.ty, l.path, n));
    for (u32 j = 1; j < count; j++) cells[a.cellFrom + ti + j] = Cell{false, Val()};
    // a new object: the construction states of the members' objects before are gone (MODEL.md 9.1), and so are the ends
    // of lifetimes explicit calls gave them (S61)
    clearStatesBelow(l, n);
    clearEndedBelow(l, n);
    clearVacantBelow(l, n);
    writes.push(key(l.alloc, ti));
    // S87 (switchPads in Machine.lean): in an initialization (`init`, initSub) the member before is the one the machine's zero
    // step made active: the union's bytes keep their padding state (MODEL.md 9.1's S87 [D]; before, padMaybeZero); otherwise the
    // old member's bytes not known, then the new member's padding bytes the storage's before its creation; a byte of the union
    // outside both members keeps its state
    if (switched && !init && n < kMaxPath) {
      Loc u = l;
      u.pathN = n;
      u.path[u.pathN++] = old;
      u64 lo, hi;
      subRange(u, lo, hi);
      setPads(l.alloc, lo, hi, repr::Pad::Opaque);
      for (u32 i = 0; i < runs.n; i++) setPads(l.alloc, runs[i].lo, runs[i].hi, runs[i].p);
    }
    free(runs.p);
  }

  // endActive in Machine.lean (S57): end the lifetime of the active member of the union object at the first `n` steps of
  // `l`, if any: its record and storage without a value, the construction states of the objects within it gone.
  void endActive(const Loc& l, u32 n, bool fold = false) {
    const Alloc& a = allocs[l.alloc];
    u32 ti = cellIndex(a.ty, l.path, n);
    u32 count = L.cellCount(types, typeAt(a.ty, l.path, n));
    for (u32 j = 0; j < count; j++) cells[a.cellFrom + ti + j] = Cell{false, Val()};
    clearStatesBelow(l, n);
    clearEndedBelow(l, n);
    clearVacantBelow(l, n);
    writes.push(key(l.alloc, ti));
    // S81: the member's storage, an ended object's: its padding state not known; as a step of a folded initialization (`fold`)
    // S87: the padding state kept (before, padMaybeZero)
    if (!fold) {
      Loc u = l;
      u.pathN = n;
      u64 lo, hi;
      subRange(u, lo, hi);
      setPads(l.alloc, lo, hi, repr::Pad::Opaque);
    }
  }

  // [conv.ptr]/3: a pointer to class `cls` converted to a pointer to its base class at the path of
  // base-specifiers `n` (`nN` steps), into `out`: the null pointer value stays null; a pointer to an
  // object of the class points to its base class subobject, through a virtual base class the subobject of
  // the most derived object, for an object within its lifetime or its period of construction or
  // destruction whose bases derived from the target have begun their construction ([class.cdtor]/3); for
  // the result of a final overrider with a covariant reference return type (`ptr` false), the base class
  // subobject of the glvalue ([dcl.init.ref]/5, [basic.life]/8; upcastPtr in Machine.lean).
  bool upcastPtr(lookup::ClassId cls, const u32* n, u32 nN, const Ptr& p, bool ptr, Ptr& out) {
    if (p.kind == PK::Null) {
      out = p;
      return true;
    }
    Loc l;
    // a pointer past the end of an object: [conv.ptr]/3 defines the result for a pointer to an object of the derived
    // class only ([defns.undefined]; S46, before a limit)
    if (!objectPath(p, l))
      return ub("[conv.ptr]/3, [defns.undefined]", "a pointer past the end of an object converted to a pointer to a base class");
    TypeId at = typeAt(allocs[l.alloc].ty, l.path, l.pathN);
    if (types[at].kind != TyKind::Class || types[at].cls != cls)
      return ub("[conv.ptr]/3, [defns.undefined]",
                "a pointer that does not point to an object of the derived class converted to a base class");
    const Loc from = l;
    const lookup::ClassId fromCls = cls;
    // to a virtual base class or a base class of one: [conv.ptr]/3, [class.cdtor]/3
    if (ptr && crossesVirtual(cls, n, nN)) {
      Loc tgt;
      if (!extend(l, n, nN, tgt)) return false;
      TypeId bt = typeAt(allocs[tgt.alloc].ty, tgt.path, tgt.pathN);
      if (types[bt].kind == TyKind::Class && !checkVirtualAll(l, cls, types[bt].cls)) return false;
    }
    for (u32 i = 0; i < nN; i++) {
      u32 k = n[i];
      Loc nl;
      if (!stepTo(l, cls, k, ptr, nl)) return false;
      const ClassLayout* c = L.cls(cls);
      cls = c && k < c->membersN ? types[L.member(*c, k)].cls : cls;
      l = nl;
    }
    // [class.cdtor]/1, /3: the object's construction has begun and its destruction has not completed,
    // and so for its base class subobjects derived from the target (MODEL.md 9.1)
    if (nN > 0) {
      if (!checkStarted(from, fromCls, true)) return false;
      TypeId bt = typeAt(allocs[l.alloc].ty, l.path, l.pathN);
      if (types[bt].kind == TyKind::Class && !checkDerivedBases(from, fromCls, types[bt].cls)) return false;
    }
    out = addrOf(l);
    return true;
  }
  // dynamic_cast of the pointer `p` to the polymorphic class `cls` to a pointer to class `tgt`, or to cv
  // void (`tgt` none), by the run-time check ([expr.dynamic.cast]/6 to /10; dynCastPtr in Machine.lean):
  // the null pointer value to the null pointer value (/6); otherwise a pointer to an object of class
  // `cls` within its lifetime or its period of construction or destruction (/7, [basic.life]/7), the
  // innermost object under construction or destruction of its lattice considered the most derived object
  // ([class.cdtor]/6, [class.base.init]/18), whose record of the dynamic type gives the most derived
  // object and the subobject's canonical path in it: for void that object (/8), else the result of the
  // check (dyncast::cast, /9) formed through the most derived object, or the null pointer value (/10).
  // `glv`: the operand is a glvalue, `p` its address (dynCastRef); it selects the messages only.
  bool dynCastPtr(lookup::ClassId cls, lookup::ClassId tgt, const Ptr& p, Ptr& out, bool glv = false) {
    auto outside = [&] {
      return glv ? ub("[expr.dynamic.cast]/7, [basic.life]/8",
                      "the operand of a dynamic_cast refers to an object outside its lifetime that is not under construction or destruction")
                 : ub("[expr.dynamic.cast]/7, [basic.life]/7",
                      "the operand of a dynamic_cast points to an object outside its lifetime that is not under construction or destruction");
    };
    auto notType = [&] {
      return glv ? ub("[expr.dynamic.cast]/7", "the operand of a dynamic_cast does not refer to an object of its type")
                 : ub("[expr.dynamic.cast]/7", "the operand of a dynamic_cast does not point to an object of its type");
    };
    if (p.kind == PK::Null) {
      out = p;
      return true;
    }
    Loc l;
    if (!objectPath(p, l)) return notType();
    if (l.alloc >= allocs.n) return internal("bad allocation");
    if (!allocs[l.alloc].live) return outside();
    TypeId at = typeAt(allocs[l.alloc].ty, l.path, l.pathN);
    if (types[at].kind != TyKind::Class || types[at].cls != cls) return notType();
    // in the constant mode (S56), [expr.const.core]/2: a dynamic_cast on a glvalue that refers to an object whose dynamic
    // type is constexpr-unknown (dynUnknownAt; a pointer operand, or an object reached through a usable pointer value or
    // reference, S50's [I] DynUnknownVia)
    if (int unk = cq ? dynUnknownAt(l.alloc) : 0)
      return notConst(glv && unk == 1 ? NotConst::DynUnknown : NotConst::DynUnknownVia);
    // S74: an object whose lifetime a reuse, an explicit destructor call or a placement new-expression's exception ended
    // (Alloc::ended; [basic.life]/7, /8), a subobject of a partly reused one a stop (dynCastPtr in Machine.lean)
    if (int ec = endedCase(l)) return ec == 2 ? partlyStop() : outside();
    CState s;
    if (stateOf(l, s) && (s == CState::Unconstructed || s == CState::Destructed)) return outside();
    lookup::ClassId d{};
    DynPhase ph;
    Ptr q;
    Loc o;
    if (!readDyn(l, d, ph, q, &o)) return outside();
    Vec<Loc> locs;
    Vec<lookup::ClassId> cs;
    if (!latticeOf(l, locs, cs)) {
      free(locs.p);
      free(cs.p);
      return internal("a dynamic_cast of a pointer to an object of a class type in no lattice");
    }
    bool good = true;
    u32 w;
    CState st;
    if (innermost(locs, cs, w, st)) {
      if (st == CState::Started)
        good = ub("[class.base.init]/18", "a dynamic_cast performed before the mem-initializers for base classes have completed");
      else if (!derivesFrom(cs[w], cls))
        good = glv ? ub("[class.cdtor]/6",
                        "the operand of a dynamic_cast refers to the object under construction or destruction and its static type is not the constructor's or destructor's own class or one of its bases")
                   : ub("[class.cdtor]/6",
                        "the operand of a dynamic_cast refers to the object under construction or destruction and its static type is not a pointer to the constructor's or destructor's own class or one of its bases");
      else if (!isBaseOrSelf(locs[w], cs[w], l))
        good = ub("[class.cdtor]/6",
                  "the operand of a dynamic_cast refers to a base class subobject of the complete object of the object under construction or destruction, not to it or a base class subobject of it");
      else if (!(d == cs[w]) || !samePathLoc(o, locs[w]))
        good = internal("a record of the dynamic type that does not hold the object under construction or destruction");
    } else if (!samePathLoc(o, locs[0])) {
      good = internal("a record of the dynamic type that does not hold the most derived object");
    }
    free(locs.p);
    free(cs.p);
    if (!good) return false;
    // the subobject's canonical path in the most derived object (recordSub's first case): the record's
    // path without the way down the primary bases from the subobject to the record
    Loc rp = l;
    rp.pathN = 0;
    recordPath(cls, rp);
    bool ends = q.pathN >= rp.pathN;
    for (u32 i = 0; ends && i < rp.pathN; i++) ends = q.path[q.pathN - rp.pathN + i] == rp.path[i];
    if (!ends) return internal("a record of the dynamic type that does not belong to the object");
    u32 subN = q.pathN - rp.pathN;
    Loc back;
    if (!extend(o, q.path, subN, back)) return false;
    if (!samePathLoc(back, l)) return internal("a record of the dynamic type that does not belong to the object");
    if (tgt.v == NONE) {
      out = addrOf(o);
      return true;
    }
    dyncast::Tables T{&prog.dynClasses, &prog.dynSubs};
    const dyncast::DynClass* m = T.find(d);
    if (!m) return internal("no table of a polymorphic class");
    u32 rpath[kMaxPath];
    u32 rn = 0;
    if (!dyncast::cast(T, *m, q.path, subN, tgt, rpath, rn)) {
      out = Ptr{};
      return true;
    }
    Loc res;
    if (!extend(o, rpath, rn, res)) return false;
    out = addrOf(res);
    return true;
  }
  // S75 (dynOperand in Machine.lean): the check of the operand of a dynamic_cast whose result is the operand or its implicit
  // conversion ([expr.dynamic.cast]/3, /4; TK::DynCheck), the pointer `p` to class `cls` (`glv`: the address of a glvalue
  // operand): the null pointer value, or a pointer to an object of class `cls` within its lifetime or its period of
  // construction or destruction ([expr.dynamic.cast]/7, [basic.life]/7, /8's dynamic_cast bullets; [class.cdtor]/6,
  // [class.base.init]/18 for the innermost object under construction or destruction); at the start of storage an
  // allocation function call returned, implicit object creation's choice for `cls` (startPtrAs). Nothing is checked during
  // the constant initializations at the program's start.
  bool dynOperand(lookup::ClassId cls, Ptr& p, bool glv) {
    if (p.kind == PK::Null || constPhase) return true;
    auto outside = [&] {
      return glv ? ub("[expr.dynamic.cast]/7, [basic.life]/8",
                      "the operand of a dynamic_cast refers to an object outside its lifetime that is not under construction or destruction")
                 : ub("[expr.dynamic.cast]/7, [basic.life]/7",
                      "the operand of a dynamic_cast points to an object outside its lifetime that is not under construction or destruction");
    };
    auto notType = [&] {
      return glv ? ub("[expr.dynamic.cast]/7", "the operand of a dynamic_cast does not refer to an object of its type")
                 : ub("[expr.dynamic.cast]/7", "the operand of a dynamic_cast does not point to an object of its type");
    };
    {
      Ptr c = canonStart(p);
      if (c.kind == PK::Whole && !c.past && c.pathN == 0 && c.alloc < allocs.n) {
        const Alloc& al = allocs[c.alloc];
        const ClassLayout* cl = L.cls(cls);
        if (al.call && al.live && al.noObj && !al.view && !(cl && cl->implicitLifetime && !cl->dynamic))
          return ub("[expr.dynamic.cast]/7, [intro.object]/13", "the operand of a dynamic_cast designates the start of storage an allocation function returned holding no object a new-expression created, and its class is not an implicit-lifetime class ([class.prop]/8): implicit object creation creates no object of the class there, so none is within its lifetime");
      }
    }
    if (!startPtrAs(p, types.classT(cls), NONE)) return false;
    Loc l;
    if (!objectPath(p, l)) return notType();
    if (l.alloc >= allocs.n) return internal("bad allocation");
    if (!allocs[l.alloc].live) return outside();
    if (allocs[l.alloc].noObj) return notType();
    TypeId at = unqual(typeAt(allocs[l.alloc].ty, l.path, l.pathN));
    if (types[at].kind != TyKind::Class || types[at].cls != cls) return notType();
    if (int ec = endedCase(l)) return ec == 2 ? partlyStop() : outside();
    if (vacantAt(l, false)) return outside();
    // [class.union.general]/2: a member of a union that is not its active member is not within its lifetime
    {
      const Alloc& a = allocs[l.alloc];
      for (u32 i = 0; i < l.pathN; i++) {
        if (!unionAt(l, i)) continue;
        const Cell& c = cells[a.cellFrom + cellIndex(a.ty, l.path, i)];
        if (!c.init || c.v.i != l.path[i]) return outside();
      }
    }
    CState s;
    if (stateOf(l, s) && (s == CState::Unconstructed || s == CState::Destructed)) return outside();
    Vec<Loc> locs;
    Vec<lookup::ClassId> cs;
    if (!latticeOf(l, locs, cs)) {
      free(locs.p);
      free(cs.p);
      return internal("a dynamic_cast of a pointer to an object of a class type in no lattice");
    }
    bool good = true;
    u32 w;
    CState st;
    if (innermost(locs, cs, w, st)) {
      if (st == CState::Started)
        good = ub("[class.base.init]/18", "a dynamic_cast performed before the mem-initializers for base classes have completed");
      else if (!derivesFrom(cs[w], cls))
        good = glv ? ub("[class.cdtor]/6",
                        "the operand of a dynamic_cast refers to the object under construction or destruction and its static type is not the constructor's or destructor's own class or one of its bases")
                   : ub("[class.cdtor]/6",
                        "the operand of a dynamic_cast refers to the object under construction or destruction and its static type is not a pointer to the constructor's or destructor's own class or one of its bases");
      else if (!isBaseOrSelf(locs[w], cs[w], l))
        good = ub("[class.cdtor]/6",
                  "the operand of a dynamic_cast refers to a base class subobject of the complete object of the object under construction or destruction, not to it or a base class subobject of it");
    }
    free(locs.p);
    free(cs.p);
    return good;
  }
  // The subobject at `q` (of length `m`) of the object at `base`.
  bool extend(const Loc& base, const u32* q, u32 m, Loc& out) {
    out = base;
    if (out.pathN + m > kMaxPath) return stop("limit", "objects nested too deeply");
    for (u32 i = 0; i < m; i++) out.path[out.pathN++] = q[i];
    // by its canonical path (subLoc in Machine.lean): a step through a virtual base class goes to the
    // subobject of the most derived object
    if (L.anyVirtual) {
      u32 p[kMaxPath], n;
      if (!L.canon(types, allocs[out.alloc].ty, out.path, out.pathN, p, n, kMaxPath))
        return stop("limit", "objects nested too deeply");
      for (u32 i = 0; i < n; i++) out.path[i] = p[i];
      out.pathN = n;
    }
    return true;
  }
  // The value of an object of the type with every scalar zero.
  Val zeroObj(TypeId ty) {
    Val v;
    v.kind = VK::Obj;
    v.objFrom = objCells.n;
    zeroCells(ty, objCells);
    v.objN = objCells.n - v.objFrom;
    return v;
  }
  // The initializations of the subobjects of the object at `base`, in order. Each element's
  // initialization is sequenced before the next ([dcl.init.aggr]/8, [dcl.init.list]/4);
  // `fresh` starts the accesses of each anew, for the initialization of a declared object.
  bool initList(const Loc& base, u32 from, u32 n, bool fresh, bool asBase = false) {
    // the initialization of a declared object (initObject in Machine.lean)
    if (fresh) return initKnown([&] { return initItems(base, from, n, fresh, asBase); });
    return initItems(base, from, n, fresh, asBase);
  }
  // The number of initializations of the item at `from + i` of the list from `from`, `n` long, run as one
  // (fullItems in Machine.lean): one, or a full-expression of its own with its marks, TK::FullStart to the
  // TK::FullEnd at its depth ([intro.execution]/5).
  u32 itemLen(u32 from, u32 n, u32 i) const {
    if (prog.exprs[prog.inits[from + i].e].kind != TK::FullStart) return 1;
    u32 depth = 0;
    for (u32 j = i + 1; j < n; j++) {
      TK k = prog.exprs[prog.inits[from + j].e].kind;
      if (k == TK::FullStart) depth++;
      else if (k == TK::FullEnd) {
        if (depth == 0) return j - i + 1;
        depth--;
      }
    }
    return n - i;
  }
  bool initItems(const Loc& base, u32 from, u32 n, bool fresh, bool asBase) {
    for (u32 i = 0; i < n; i++) {
      const TInit in = prog.inits[from + i];
      Loc target;
      if (!extend(base, prog.paths.p + in.pathFrom, in.pathN, target)) return false;
      const TExpr& x = prog.exprs[in.e];
      bool good;
      if (x.kind == TK::FullStart) {
        // [intro.execution]/5: a full-expression of its own, which semantic analysis marked: its temporaries
        // are destroyed at its end ([class.temporary]/4), before the next initialization
        u32 len = itemLen(from, n, i);
        u32 inner = len >= 2 && prog.exprs[prog.inits[from + i + len - 1].e].kind == TK::FullEnd ? len - 2 : len - 1;
        good = full([&] { return initItems(base, from + i + 1, inner, false, asBase); });
        i += len - 1;
      } else if (x.kind == TK::FullEnd) {
        return internal("the end of a full-expression that did not begin");
      } else if (x.kind == TK::SetState) {
        // a step that records construction states: not an initialization of the subobject
        good = setStates(target, x);
      } else if (x.kind == TK::Done) {
        // [except.ctor]/3: the subobject is known to be initialized
        knownDone(target, static_cast<TypeId>(x.value), x.flag);
        good = true;
      } else if (x.kind == TK::Padding) {
        // S83: the mark of the padding bits of a zero-initialization the draft performs, or of a folded form (padMark)
        padMark(target, x);
        good = true;
      } else if (x.kind == TK::InThis) {
        // [expr.prim.this]/5: in a default member initializer, `this` points to the object
        // whose member it initializes
        Loc self;
        if (!extend(base, prog.paths.p + x.argsFrom, x.argsN, self)) return false;
        Val saved = thisVal;
        thisVal = ptrVal(addrOf(self));
        good = initSub(target, x.a);
        thisVal = saved;
      } else {
        good = initSub(target, in.e, asBase);
      }
      if (!good) return false;
      if (fresh) {
        reads.n = 0;
        writes.n = 0;
      }
    }
    return true;
  }
  // Initialize the object at `l` from `e`: in place for a class, else with its value.
  bool initSub(const Loc& l, u32 e, bool asBase = false) {
    if (l.alloc >= allocs.n) return internal("bad allocation");
    // initializing a member of a union begins its lifetime ([basic.life]/2, [dcl.init.aggr]/6)
    for (u32 i = 0; i < l.pathN; i++)
      if (unionAt(l, i)) setActive(l, i, l.path[i], true);
    TypeId at = typeAt(allocs[l.alloc].ty, l.path, l.pathN);
    if (types[at].kind == TyKind::Class) return evalInto(e, l, asBase);
    Val v;
    if (prog.exprs[e].kind == TK::Zero) {
      if (!evalR(e, Val(), Val(), v) || !storeValRaw(l, v)) return false;
      // S81: a zero step of the machine over an array of class objects; S83: as evalInto's Zero, no change of the padding state
      // (S87: before, trickPad's union case)
      return true;
    }
    return evalR(e, Val(), Val(), v) && storeVal(l, v);
  }
  // The subobjects at the paths of the step `x` (TK::SetState) from the object at `l` enter its state.
  bool setStates(const Loc& l, const TExpr& x) {
    for (u32 i = 0; i < x.argsN;) {
      u32 len = prog.args[x.argsFrom + i++];
      Loc s;
      if (!extend(l, prog.args.p + x.argsFrom + i, len, s)) return false;
      i += len;
      setStateAt(s, static_cast<CState>(x.op));
    }
    return true;
  }
  // [class.ctor.general]/5: the constructor initializes the object at `l`, `this` pointing to it, as
  // the constructor of a most derived object (`complete`) or of a base class subobject (ctorInto); a
  // delegating constructor's target leaves the steps after its body (`finish`) to it.
  bool ctorInto(const TExpr& x, const Loc& l, bool complete, bool finish = true) {
    // in the constant mode, [expr.const.core]/2 for the invocation (constCtor; S55, S53 stopped here)
    if (cq && !constCtor(x.fn, l)) return false;
    const TFun* f = defn(x.fn);
    if (!f) return internal("no definition of the constructor");
    Vec<u32> params;
    bool good = initParams(x, f, params);
    if (good) {
      Vec<u64> r0, w0;
      for (u32 i = 0; i < reads.n; i++) r0.push(reads[i]);
      for (u32 i = 0; i < writes.n; i++) w0.push(writes[i]);
      Val unused;
      good = call(f, params, ptrVal(addrOf(l)), nullptr, unused, &l, complete, finish);
      free(reads.p);
      free(writes.p);
      reads = r0;
      writes = w0;
    } else {
      endParams(params, false, callDepth);
    }
    free(params.p);
    return good;
  }
  // Initialize the object at `l` with the prvalue `e` of class type: the object is the result
  // object of `e` ([dcl.init.general]/16, [basic.lval]/5).
  bool evalInto(u32 e, const Loc& l, bool asBase = false) {
    Depth d(*this);
    if (!d.ok) return false;
    const TExpr& x = prog.exprs[e];
    // a delegating constructor's target constructor, which leaves the steps after its body to the
    // delegating constructor ([class.base.init]/6; TExpr.target)
    if (x.kind == TK::Target) {
      const TExpr& y = prog.exprs[x.a];
      if (y.kind == TK::Ctor) return ctorInto(y, l, !asBase, false);
      return evalInto(x.a, l, asBase);
    }
    // the initialization of a base class subobject of a class with a virtual base class: its
    // constructor runs as that of a base class subobject, and zero-initialization reaches its
    // non-virtual part ([class.base.init]/7, [dcl.init.general]/5; TExpr.asBase)
    if (asBase && x.kind == TK::Ctor) return ctorInto(x, l, false);
    // as a base class subobject whose constructor's base class subobject is within a virtual base class
    // subobject, the invocation and the evaluation of the arguments are omitted ([class.inhctor.init]/1)
    if (asBase && x.kind == TK::Inherit) {
      if (x.flag) return initKnown([&] { return initList(l, u32(x.value2 >> 32), u32(x.value2), false); });
      return inheritInto(x, l, x.value2);
    }
    if (asBase && x.kind == TK::Inherited) return inheritedInto(x, l, false);
    if (asBase && x.kind == TK::Zero) {
      Val v;
      v.kind = VK::Obj;
      v.objFrom = objCells.n;
      zeroCells(static_cast<TypeId>(x.value), objCells, 1000, true);
      v.objN = objCells.n - v.objFrom;
      if (!storeValRaw(l, v)) return false;
      // S81: a zero step of the machine; S83: one that stands for an aggregate initialization's, a zero-initialization the draft
      // performs being marked (TK::Padding set), so it changes no padding state (S87: before, trickPad's union case)
      return true;
    }
    switch (x.kind) {
      case TK::AsBase: return evalInto(x.a, l, true);
      case TK::Build:
        // zero-initialized, then the values written in element order ([dcl.init.aggr]/8); S65: unless a subobject is not
        // zero-initialized (buildZeroes), the rest then zeroed by the list's own Zero steps
        if (buildZeroes(prog, x) && !storeValRaw(l, zeroObj(static_cast<TypeId>(x.value)))) return false;
        // S81: the padding: the machine's zero-initialization before an aggregate initialization changes no padding state (S87:
        // before, trickPad's union case); S83: a value-initialization's zero-initialization and a folded form's padding are steps
        // of the list (TK::Padding, padMark)
        {
          // S85: a folded form whose last step gives the padding states its initialization gave (TK::Padding, `op` 1): the
          // padding ranges its other steps set are dropped, the storage's padding state as before the form, then that
          // step's ranges written (padMark; MODEL.md 9.1's S85 [D])
          u32 n = x.argsN;
          const TInit* last = n > 0 ? &prog.inits[x.argsFrom + n - 1] : nullptr;
          bool folded = last && last->pathN == 0 && prog.exprs[last->e].kind == TK::Padding && !prog.exprs[last->e].flag &&
                        prog.exprs[last->e].op == 1;
          u32 before = allocs[l.alloc].pads;
          if (folded) n--;
          if (!initKnown([&] { return initList(l, x.argsFrom, n, false); })) return false;
          if (folded) {
            allocs[l.alloc].pads = before;
            padMark(l, prog.exprs[prog.inits[x.argsFrom + n].e]);
          }
          return true;
        }
      case TK::Cond: {
        if (x.flag) break;
        u64 c;
        return evalInt(x.a, Val(), Val(), c) && evalInto(c != 0 ? x.b : x.c, l);
      }
      case TK::Comma: return evalDiscard(x.a, Val(), Val()) && evalInto(x.b, l);
      case TK::Call: case TK::MCall: case TK::CallPtr: {
        Val unused;
        return invoke(e, &l, unused);
      }
      // a step of a constructor: the object's dynamic type is now its class, in this phase
      // (S56: also in the constant mode, for an object created within the evaluation; S53 to S55 stopped here)
      case TK::SetDynamic:
        setDyn(l, x.cls, static_cast<DynPhase>(x.op), prog.args.p + x.argsFrom, x.argsN);
        return true;
      case TK::SetState: return setStates(l, x);
      // S57: a step of a folded initialization: the union has no active member
      case TK::EndActive: endActive(l, l.pathN, true); return true;
      // S65: the mark of a subobject not zero-initialized, which the zero-initialization before the list left out
      case TK::Uninit: return true;
      case TK::Ctor: return ctorInto(x, l, true);
      // [class.inhctor.init]/1: an initialization by an inherited constructor, a single call
      case TK::Inherit: return inheritInto(x, l, x.value);
      // the base class subobject that the inherited constructor initializes, on its parameters
      case TK::Inherited: return inheritedInto(x, l, true);
      // S81: a zero step of the machine; S83: as AsBase's, no change of the padding state (S87)
      case TK::Zero: {
        Val v;
        return evalR(e, Val(), Val(), v) && storeValRaw(l, v);
      }
      default: break;
    }
    Val v;
    return evalR(e, Val(), Val(), v) && storeVal(l, v);
  }
  // [class.inhctor.init]/1: the object at `l` initialized by the inherited constructor of `x` with its
  // arguments, by the list at `list` (TExpr.inherit's): the complete initialization is a single function
  // call, the constructor's parameters initialized before any part of the object and destroyed as a call's
  // ([expr.call]/7); [except.ctor]/3 for the subobjects known to be initialized. Mirrors inheritInto.
  bool inheritInto(const TExpr& x, const Loc& l, u64 list) {
    // in the constant mode, [expr.const.core]/2 for the invocation of the inherited constructor, its FunId the base
    // class's constructor's (constCtor; S55, S53 stopped here)
    if (cq && !constCtor(x.fn, l)) return false;
    const TFun* f = defn(x.fn);
    if (!f) return internal("no definition of the inherited constructor");
    Vec<u32> params;
    bool good = initParams(x, f, params);
    if (good) {
      const TFun* savedF = inhFun;
      const Vec<u32>* savedP = inhParams;
      inhFun = f;
      inhParams = &params;
      good = initKnown([&] { return initList(l, u32(list >> 32), u32(list), false); });
      inhFun = savedF;
      inhParams = savedP;
    }
    good = endParams(params, good, callDepth + 1) && good;
    free(params.p);
    return good;
  }
  // The base class subobject at `l` initialized by the inherited constructor of the enclosing Inherit, on
  // the parameters initialized there, as the constructor of a most derived object (`complete`) or of a base
  // class subobject; they stay until that initialization ends. Mirrors inheritedInto.
  bool inheritedInto(const TExpr& x, const Loc& l, bool complete) {
    // the constructor's invocation was checked by inheritInto (S55; S53 stopped here)
    if (!inhFun || !(inhFun->fn == x.fn)) return internal("an inherited constructor outside its initialization");
    const TFun* f = inhFun;
    const Vec<u32>* ps = inhParams;
    inhFun = nullptr;
    inhParams = nullptr;
    Vec<u64> r0, w0;
    for (u32 i = 0; i < reads.n; i++) r0.push(reads[i]);
    for (u32 i = 0; i < writes.n; i++) w0.push(writes[i]);
    Val unused;
    bool good = call(f, *ps, ptrVal(addrOf(l)), nullptr, unused, &l, complete, true, true);
    free(reads.p);
    free(writes.p);
    reads = r0;
    writes = w0;
    inhFun = f;
    inhParams = ps;
    return good;
  }
  // The parameters of the call `x` of `f`, each a new object initialized with its argument
  // ([expr.call]/7), in the order semantic analysis recorded: [expr.call]/8, the
  // initializations are indeterminately sequenced. `params` holds the objects in the order of
  // the parameters (NONE for one not yet created).
  bool initParams(const TExpr& x, const TFun* f, Vec<u32>& params) {
    if (x.seq == Seq::Unset && !cq) return undecided();   // [intro.execution]/16 in the constant mode (S52)
    u32 n = x.argsN < f->paramsN ? x.argsN : f->paramsN;
    for (u32 i = 0; i < n; i++) params.push(NONE);
    for (u32 j = 0; j < n; j++) {
      u32 i = x.seq == Seq::Reversed ? n - 1 - j : j;
      TypeId ty = prog.params[f->paramsFrom + i].ty;
      u32 a = alloc(ty, false);
      allocs[a].pad = repr::Pad::Err;   // S81: a parameter, automatic storage duration ([basic.indet]/1)
      params[i] = a;
      // [class.temporary]/6: the temporaries its initialization extends (TK::Extend, its reference members', S45)
      // are the parameter's
      u32 mark = extended.n;
      bool ok = initSub(Loc{a, {}, 0}, prog.args[x.argsFrom + i]);
      Vec<u32> ext;
      for (u32 k = mark; k < extended.n; k++) ext.push(extended[k]);
      extended.n = mark;
      if (!ok) {
        // a parameter whose initialization an exception leaves is not constructed (endParams), and the
        // temporaries its initialization extended are destroyed, as a reference variable's are ([except.ctor]/3)
        if (ext.n > 0 && unwinds(callDepth)) cleanup([&] { return destroyAll(ext.p, ext.n); });
        free(ext.p);
        return false;
      }
      // [expr.call]/7, implementation-defined, decided by semantic analysis (TParam::atEnd): a
      // parameter destroyed at the end of the full-expression of the call is one of its
      // temporaries; the others end when the function exits. Either way in the reverse order of
      // construction, each just before the temporaries its initialization extended ([class.temporary]/11)
      if (paramAtEnd(f->paramsFrom + i)) {
        for (u32 k = 0; k < ext.n; k++) temps.push(ext[k]);
        temps.push(a);
      } else {
        for (u32 k = 0; k < ext.n; k++) ownedBy.push(OwnedBy{a, ext[k]});
        paramPos.push(ParamPos{a, temps.n});
      }
      free(ext.p);
    }
    return true;
  }
  // The temporaries `owner` owns (ownedBy), destroyed, newest first, just after it: as the execution goes on if
  // `good`, else on the way of the exception in flight at call depth `depth` (cleanup); whether it goes on.
  bool destroyOwned(u32 owner, bool good, u32 depth) {
    Vec<u32> ts;
    u32 w = 0;
    for (u32 i = 0; i < ownedBy.n; i++) {
      if (ownedBy[i].owner == owner) ts.push(ownedBy[i].alloc);
      else ownedBy[w++] = ownedBy[i];
    }
    ownedBy.n = w;
    bool r = good;
    if (ts.n > 0) {
      if (good) r = destroyAll(ts.p, ts.n);
      else if (unwinds(depth)) cleanup([&] { return destroyAll(ts.p, ts.n); });
    }
    free(ts.p);
    return r;
  }
  // The end of the parameters among `ps` that are not the full-expression's temporaries (whose lifetime ends when
  // their function exits; endParams in Machine.lean), in the reverse order of their construction (of their
  // allocation), each destroyed just before the temporaries its initialization extended (S45): as the execution goes on if
  // `good`, else on the way of the exception in flight at call depth `depth`. Whether it goes on.
  bool endParams(const Vec<u32>& ps, bool good, u32 depth, bool all = false) {
    Vec<u32> own;
    for (u32 i = 0; i < ps.n; i++)
      if (ps[i] != NONE) {
        // (one destroyed at the end of the full-expression is one of its temporaries already)
        bool temp = false;
        for (u32 k = 0; k < temps.n && !temp && !all; k++) temp = temps[k] == ps[i];
        if (!temp) own.push(ps[i]);
      }
    for (u32 i = 1; i < own.n; i++)
      for (u32 j = i; j > 0 && own[j - 1] < own[j]; j--) {
        u32 t = own[j]; own[j] = own[j - 1]; own[j - 1] = t;
      }
    // [except.ctor]/2 (S46): an exception that ends the call gives each to the full-expression where its initialization
    // completed, to be destroyed with its temporaries in the reverse order of the completion of their construction
    if (!good && unwinds(depth)) {
      for (u32 i = 0; i < own.n; i++) unwindParam(own[i]);
      free(own.p);
      return good;
    }
    for (u32 i = 0; i < own.n; i++) {
      dropParamPos(own[i]);
      // the parameter itself first ([class.dtor]/13): under ParamEnd::AtExit (S46) one of a class with a destructor
      // that is not trivial ends here (before S46 its lifetime ended without its destructor)
      u32 a = own[i];
      if (good) good = destroyAll(&a, 1);
      else if (unwinds(depth)) cleanup([&] { return destroyAll(&a, 1); });
      killAlloc(a);
      good = destroyOwned(a, good, depth);
    }
    free(own.p);
    return good;
  }
  // The entry of paramPos of the parameter at allocation `a`, removed (NONE if it has none: one whose initialization did
  // not complete).
  u32 dropParamPos(u32 a) {
    u32 n = NONE, w = 0;
    for (u32 i = 0; i < paramPos.n; i++) {
      if (paramPos[i].alloc == a) n = paramPos[i].n;
      else paramPos[w++] = paramPos[i];
    }
    paramPos.n = w;
    return n;
  }
  // unwindParams in Machine.lean: the parameter at `a`, with the temporaries its initialization extended (ownedBy),
  // put among the full-expression's temporaries where its initialization completed (S46).
  void unwindParam(u32 a) {
    u32 n = dropParamPos(a);
    if (n == NONE) {
      killAlloc(a);
      return;
    }
    Vec<u32> block;
    u32 w = 0;
    for (u32 i = 0; i < ownedBy.n; i++) {
      if (ownedBy[i].owner == a) block.push(ownedBy[i].alloc);
      else ownedBy[w++] = ownedBy[i];
    }
    ownedBy.n = w;
    block.push(a);
    if (n > temps.n) n = temps.n;
    u32 old = temps.n;
    for (u32 i = 0; i < block.n; i++) temps.push(0);
    for (u32 i = old; i > n; i--) temps[i - 1 + block.n] = temps[i - 1];
    for (u32 i = 0; i < block.n; i++) temps[n + i] = block[i];
    free(block.p);
  }
  // A class prvalue reached as a value: semantic analysis gives every evaluated class prvalue
  // its result object, an object it initializes or a temporary it materializes
  // ([class.temporary]/2, [expr.context]/2), so the machine never creates one itself.
  bool noResult() {
    // in the constant mode, the value of a class prvalue the evaluation gives as its result (S52)
    if (cq) return notConst(NotConst::NotYet, "a result of class type (slice 3 of the constant evaluation of calls, CLAUDE.md \"Next\")");
    return internal("a class prvalue without a result object");
  }
  // In the constant mode (S52; constThrow in Machine.lean): a throw-expression constructs an exception object, or
  // rethrows, which no handler within the evaluation destroys ([expr.const.core]/2: "a construction of an exception
  // object, unless the exception object ... [is] destroyed within the evaluation of E", "a throw-expression with no
  // operand, unless there is a currently handled exception whose exception object was constructed within the evaluation
  // of E"); within a try block of the evaluation, not in the reference yet (slice 4).
  bool constThrow() {
    for (u32 i = 0; i < guards.n; i++)
      if (guards[i].kind == GK::Try)
        return notConst(NotConst::NotYet, "a throw-expression within a try block of the evaluation (slice 4 of the constant evaluation of calls, CLAUDE.md \"Next\")");
    return notConst(NotConst::Exception);
  }
  // The definition of the function a Call, MCall or Ctor node calls (Program.def?).
  const TFun* callee(const TExpr& x) const { return defn(x.fn); }
  Val zeroOf(TypeId ty) const {
    if (types[ty].kind == TyKind::MemPtr) return memPtrVal(Ptr());  // the null member pointer value
    bool pointer = types[ty].kind == TyKind::Ptr || types[ty].kind == TyKind::Ref;
    return pointer || types.isBasic(ty, Basic::NullptrT) ? ptrVal(Ptr()) : intVal(0);
  }

  // Runs a full-expression: the temporaries it creates are destroyed as its last step
  // ([class.temporary]/4).
  template <class F>
  bool full(F f) {
    // [expr.const.core]/2, [implimits]: in the constant mode, the full-expressions evaluated (S52)
    if (cq) {
      if (cexprs >= cq->steps) {
        char m[200];
        snprintf(m, sizeof m, "full-expressions evaluated within a core constant expression [%u]", cq->steps);
        return notConst(NotConst::Limit, m);
      }
      cexprs++;
    }
    u32 mark = temps.n;
    bool good = f();
    // [except.ctor]/2: an exception leaving it destroys the temporaries constructed then
    if (!good && unwinds(callDepth)) {
      Exc saved = exc;
      exc = Exc{};
      bool ok = true;
      for (u32 i = temps.n; ok && i > mark; i--)
        if (allocs[temps[i - 1]].live && needsDtor(allocs[temps[i - 1]].ty)) ok = destroyObj(Loc{temps[i - 1], {}, 0}, allocs[temps[i - 1]].ty);
        else if (allocs[temps[i - 1]].live) ok = checkDestroyEnded(Loc{temps[i - 1], {}, 0});   // S61
      for (u32 i = mark; ok && i < temps.n; i++) killAlloc(temps[i]);
      temps.n = mark;
      if (!ok) return false;
      exc = saved;
      return false;
    }
    // [class.temporary]/4, /8: the temporaries are destroyed in the reverse order of their
    // construction, and their lifetimes end (in the constant mode too, S55)
    for (u32 i = temps.n; good && i > mark; i--)
      if (allocs[temps[i - 1]].live && needsDtor(allocs[temps[i - 1]].ty)) good = destroyObj(Loc{temps[i - 1], {}, 0}, allocs[temps[i - 1]].ty);
      else if (allocs[temps[i - 1]].live) good = checkDestroyEnded(Loc{temps[i - 1], {}, 0});   // S61
    for (u32 i = mark; good && i < temps.n; i++) killAlloc(temps[i]);
    temps.n = mark;
    return good;
  }

  // Whether objects of the type have a destructor to run: a class whose destructor is not
  // trivial, or an array of them ([class.dtor]/8).
  // S67 (arrayCookie in Machine.lean): the array allocation overhead of an array new-expression's storage for elements of type
  // `et` (DESIGN.md component 1's policy, the Itanium C++ ABI's array cookie): max(8, alignof(T)) bytes for elements with a
  // non-trivial destructor, otherwise none.
  u64 arrayCookie(TypeId et) const {
    if (!needsDtor(et)) return 0;
    u64 al = alignOf(et);
    return al > 8 ? al : 8;
  }
  // S67 (deallocCall in Machine.lean): a call of a replaceable global deallocation function by its operator-function-id, with its
  // preconditions ([new.delete.single]/10, /11, /17, /18, [new.delete.array]/9, /10, /15, /16), then the storage deallocated.
  // nonAllocCall in Machine.lean (S70): a call of the non-allocating operator new(std::size_t, void*) or operator
  // new[](std::size_t, void*) by its operator-function-id with the size `n` and the pointer argument `p0`.
  bool nonAllocCall(u64 n, const Ptr& p0, bool arr, Ptr& out) {
    out = p0;
    if (cq) return true;
    Ptr p = canonStart(p0);
    out = p;
    if (p.kind == PK::Null) return true;
    char m[400];
    if (!allocs[p.alloc].live) return viewNope("the pointer argument points into storage whose duration has ended");
    if (p.kind == PK::Whole && !p.past && p.pathN == 0 && allocs[p.alloc].call && allocs[p.alloc].noObj) {
      if (n <= storageSize(allocs[p.alloc])) return true;
      snprintf(m, sizeof m, "the region (%llu bytes) extends beyond the storage an allocation function returned", static_cast<unsigned long long>(n));
      return viewNope(m);
    }
    // S75: but the array of unsigned char a placement new-expression created at its start (callUCharArray); S76: and any other
    // objects there, but S71's and S73's array around an object of class type at its start (Alloc::around, aroundOf)
    if ((allocs[p.alloc].call && allocs[p.alloc].around != NONE) || allocs[p.alloc].aroundOf != NONE)
      return viewNope("the pointer argument points into storage an allocation function returned holding objects implicit object creation or a placement new-expression created");
    if (allocs[p.alloc].reuses != NONE || allocs[p.alloc].reusedBy != NONE)
      return viewNope("the storage is that of an allocation function call a placement new-expression reused at its start (S68)");
    // S77: a pointer past the end of an object too (before S77 a stop; nonAllocPath in Machine.lean): the region is S70's, the size
    // argument's bytes at the address the pointer represents ([basic.compound]/3); it points to no object, so the empty set never
    // gives an operation defined behavior through it (viewTarget), and viewChoose's exact object of the type there, the next member
    // or element, is what the created object becomes or transparently replaces (MODEL.md 9.1's S77 [I]). The construction states
    // checked are those of the objects containing the bytes after it: the array for an array's past-the-end pointer, else the
    // object containing the object it is past the end of.
    Loc l;
    if (!objectPath(p, l)) {
      l.alloc = p.alloc;
      l.pathN = p.pathN;
      for (u32 i = 0; i < p.pathN; i++) l.path[i] = p.path[i];
      if (p.kind == PK::Whole && l.pathN > 0) l.pathN--;
    }
    // S76: a base class subobject too (before S76 a stop): the region is the size argument's bytes at its address
    for (u32 k = 0; k <= l.pathN; k++) {
      Loc q = l;
      q.pathN = k;
      CState st;
      if (stateOf(q, st) && st != CState::Constructed)
        return viewNope("the pointer argument points to an object under construction or destruction, or into one");
    }
    u32 r;
    u64 base;
    regionBase(p.alloc, r, base);
    u64 s = base + ptrOffset(p);
    if (s + n > storageSize(allocs[r])) {
      snprintf(m, sizeof m, "the region (%llu bytes at offset %llu) extends beyond the storage of the complete object (%llu bytes)",
               static_cast<unsigned long long>(n), static_cast<unsigned long long>(s), static_cast<unsigned long long>(storageSize(allocs[r])));
      return viewNope(m);
    }
    Alloc nb{types.basic(Basic::Void), true, cells.n, 0};
    nb.call = true;
    nb.callArr = arr;
    nb.callN = n;
    nb.noObj = true;
    nb.region = r;
    nb.regionOff = s;
    nb.view = true;
    nb.viewPtr = p;
    allocs.push(nb);
    u32 pa = allocs.n - 1;
    regionLinks.push(RegionLink{pa, allocs[r].regions});
    allocs[r].regions = regionLinks.n - 1;
    out = Ptr();
    out.kind = PK::Whole;
    out.alloc = pa;
    out.pathN = 0;
    out.past = false;
    return true;
  }
  bool deallocCall(bool arr, const Ptr& p0, bool hasSize, u64 size, bool hasAlign, u64 align, bool nothrow) {
    if (p0.kind == PK::Null) return true;
    Ptr p = canonStart(p0);   // S68: the start of storage reused for an object of another type
    const char* fam = arr ? "operator new[]" : "operator new";
    const char* pre = arr ? (nothrow ? "[new.delete.array]/15, [structure.specifications]/3.4" : "[new.delete.array]/9, [structure.specifications]/3.4")
                          : (nothrow ? "[new.delete.single]/17, [structure.specifications]/3.4" : "[new.delete.single]/10, [structure.specifications]/3.4");
    const char* pre2 = arr ? (nothrow ? "[new.delete.array]/16, [structure.specifications]/3.4" : "[new.delete.array]/10, [structure.specifications]/3.4")
                           : (nothrow ? "[new.delete.single]/18, [structure.specifications]/3.4" : "[new.delete.single]/11, [structure.specifications]/3.4");
    char m[400];
    if (p.alloc >= allocs.n) return internal("bad allocation");
    // S69: a pointer into a region allocation (Alloc::region) represents an address of its storage root's storage
    u32 ra;
    u64 rbase;
    regionBase(p.alloc, ra, rbase);
    const Alloc a = allocs[ra];
    if (!a.call && !a.dynamic) {
      snprintf(m, sizeof m, "a deallocation function called with a pointer value that does not represent the address of a block of memory an earlier call of %s allocated (it points into an object with static or automatic storage duration, a temporary, or storage a non-allocating form provided)", fam);
      return ub(pre, m);
    }
    if (!a.live) return ub(pre, "a deallocation function called with a pointer value into storage an intervening call of a deallocation function deallocated");
    bool arrStorage = a.call ? a.callArr : a.arrayNew;
    if (arrStorage != arr)
      return ub(pre, arr ? "operator delete[] called for a block of memory operator new, not operator new[], allocated"
                         : "operator delete called for a block of memory operator new[], not operator new, allocated");
    u64 cookie = 0;
    if (!a.call && a.arrayNew && types[a.ty].kind == TyKind::Array) cookie = arrayCookie(types[a.ty].inner);
    if (cookie != 0)
      return ub(pre, "a deallocation function called with the address of the first element of an array new-expression's array object, which the array allocation overhead (DESIGN.md component 1's policy, the Itanium C++ ABI's array cookie for elements with a non-trivial destructor) separates from the address of the block operator new[] allocated");
    u64 off = a.noObj ? 0 : rbase + ptrOffset(p);
    if (off != 0)
      return ub(pre, "a deallocation function called with a pointer value that does not represent the address of the start of the block of memory an allocation function allocated");
    if (!hasAlign && a.aligned)
      return ub(pre2, "a deallocation function without an alignment parameter called for storage an allocation function with an alignment parameter returned");
    if (hasAlign && !a.aligned) {
      snprintf(m, sizeof m, "a deallocation function with an alignment parameter (the argument %llu) called for storage an allocation function without one returned", static_cast<unsigned long long>(align));
      return ub(pre2, m);
    }
    if (hasAlign && a.align != align) {
      snprintf(m, sizeof m, "a deallocation function whose alignment argument %llu is not the alignment argument %llu passed to the allocation function that returned the storage",
               static_cast<unsigned long long>(align), static_cast<unsigned long long>(a.align));
      return ub(pre2, m);
    }
    if (hasSize) {
      u64 asked = a.call ? a.callN
                  : (a.arrayNew && types[a.ty].kind == TyKind::Array) ? types[a.ty].bound * sizeOf(types[a.ty].inner) + cookie
                                                                       : sizeOf(a.ty);
      if (size != asked) {
        snprintf(m, sizeof m, "a deallocation function whose size argument %llu is not the size argument %llu passed to the allocation function that returned the storage",
                 static_cast<unsigned long long>(size), static_cast<unsigned long long>(asked));
        return ub(pre2, m);
      }
    }
    killAlloc(ra);
    allocs[ra].callFreed = true;
    return true;
  }
  bool needsDtor(TypeId ty) const {
    while (types[ty].kind == TyKind::Array) ty = types[ty].inner;
    if (types[ty].kind != TyKind::Class) return false;
    for (u32 i = 0; i < prog.dtors.n; i++)
      if (prog.dtors[i].cls == types[ty].cls) return true;
    return false;
  }
  // Destruction of the object at `l` of type `ty`. A class object by the plan semantic analysis
  // made for its class ([class.dtor]/13, DtorInfo): its destructor's body with `this` pointing to
  // it, then the subobjects the plan lists, in its order. A complete object of array type: its
  // elements in the reverse order of their construction ([class.dtor]/13).
  bool destroyObj(const Loc& l, TypeId ty, bool complete = true) {
    Depth d(*this);
    if (!d.ok) return false;
    // S61: an object, or a subobject it destroys, whose lifetime an explicit destructor call ended ([class.dtor]/18,
    // [basic.life]/11; MODEL.md 9.1 [I] for a trivial destructor); destroyClass checks a class's
    if (types[ty].kind == TyKind::Array && !checkDestroyEnded(l)) return false;
    if (types[ty].kind == TyKind::Array) {
      if (!needsDtor(types[ty].inner)) return true;
      for (u32 i = types[ty].bound; i > 0; i--) {
        Loc e;
        u32 k = i - 1;
        if (!extend(l, &k, 1, e) || !destroyObj(e, types[ty].inner)) return false;
      }
      return true;
    }
    return types[ty].kind != TyKind::Class || destroyClass(l, types[ty].cls, complete);
  }
  bool destroyClass(const Loc& l, lookup::ClassId cls, bool complete = true) {
    Depth d(*this);
    if (!d.ok) return false;
    if (!checkDestroyEnded(l)) return false;   // S61
    const DtorInfo* plan = nullptr;
    for (u32 i = 0; i < prog.dtors.n && !plan; i++)
      if (prog.dtors[i].cls == cls) plan = &prog.dtors[i];
    if (!plan) return true;
    // [class.cdtor]/4: during its destruction the object's dynamic type is its class, also in its virtual
    // base class subobjects
    if (plan->ownersN > 0) setDyn(l, cls, DynPhase::Destroying, prog.args.p + plan->ownersFrom, plan->ownersN);
    if (plan->vownersN > 0) setDyn(l, cls, DynPhase::Destroying, prog.args.p + plan->vownersFrom, plan->vownersN);
    // its construction states ([class.dtor]/13, MODEL.md 9.1: destructionStates): its destructor's body
    // runs, then its members are destroyed, then its base class subobjects
    setStateAt(l, CState::StartedDestructing);
    if (plan->body.v != NONE) {
      // in the constant mode, [expr.const.core]/2 for the invocation of the destructor (constDtor; S55)
      if (cq && !constDtor(plan->body)) return false;
      const TFun* f = defn(plan->body);
      if (!f) return internal("no definition of the destructor");
      Vec<u32> none;
      Vec<u64> r0, w0;
      for (u32 i = 0; i < reads.n; i++) r0.push(reads[i]);
      for (u32 i = 0; i < writes.n; i++) w0.push(writes[i]);
      Val unused;
      bool good = call(f, none, ptrVal(addrOf(l)), nullptr, unused);
      free(reads.p);
      free(writes.p);
      reads = r0;
      writes = w0;
      if (!good) return false;
    }
    // S61: a subobject its body destroyed by an explicit call, which the destructor destroys again
    if (!checkDestroyEnded(l, true)) return false;
    for (u32 i = 0; i < plan->partsN; i++) {
      if (i == plan->members) setStateAt(l, CState::DestructingBases);
      const DtorPart& part = prog.dtorParts[plan->partsFrom + i];
      Loc m;
      if (!extend(l, prog.paths.p + part.pathFrom, part.pathN, m) || !destroyClass(m, part.cls, !part.sub)) return false;
    }
    if (plan->members >= plan->partsN) setStateAt(l, CState::DestructingBases);
    // [class.dtor]/13: the virtual base class subobjects last, by the most derived object's destructor
    for (u32 i = 0; complete && i < plan->vpartsN; i++) {
      const DtorPart& part = prog.dtorParts[plan->vpartsFrom + i];
      Loc m;
      if (!extend(l, prog.paths.p + part.pathFrom, part.pathN, m) || !destroyClass(m, part.cls, false)) return false;
    }
    // its destruction is over, and with it the record of its dynamic type ([basic.life]/1)
    if (plan->ownersN > 0) setDyn(l, cls, DynPhase::Destroying, prog.args.p + plan->ownersFrom, plan->ownersN, true);
    if (complete && plan->vownersN > 0) setDyn(l, cls, DynPhase::Destroying, prog.args.p + plan->vownersFrom, plan->vownersN, true);
    setStateAt(l, CState::Destructed);
    return true;
  }
  // Destroy the objects of the allocations, the last first, and end their lifetimes. In the constant mode an object
  // created within the evaluation is destroyed by its class's plan as at run time (S55: the snapshot has the plans of the
  // classes complete at the point; each user-provided destructor's invocation checked, constDtor); before S55 one whose
  // destructor is not trivial stopped here (S53).
  bool destroyAll(const u32* as, u32 n) {
    for (u32 i = n; i > 0; i--) {
      if (allocs[as[i - 1]].live && needsDtor(allocs[as[i - 1]].ty)) {
        if (!destroyObj(Loc{as[i - 1], {}, 0}, allocs[as[i - 1]].ty)) return false;
      } else if (allocs[as[i - 1]].live && !checkDestroyEnded(Loc{as[i - 1], {}, 0})) {   // S61
        return false;
      }
    }
    for (u32 i = 0; i < n; i++) killAlloc(as[i]);
    return true;
  }

  static bool has(const Vec<u64>& v, u64 k) {
    for (u32 i = 0; i < v.n; i++)
      if (v[i] == k) return true;
    return false;
  }
  // An order of evaluation that semantic analysis did not decide (Sema::sequence).
  bool undecided() { return internal("an order of evaluation that semantic analysis did not decide"); }
  // S65 (validAlignment in Machine.lean): a valid alignment value, the policy's every power of two std::size_t represents.
  static bool validAlignment(u64 v) { return v != 0 && (v & (v - 1)) == 0; }
  // S65: the evaluations of a new-expression's allocation function's arguments with a new-placement (TK::NewObj,
  // TK::NewArray), in the order recorded ([expr.call]/8): the bound `bnd` (into `bv`), the alignment argument `x.c` (into
  // `alignV`, checked when `check`: [new.delete.general]/1) and the argument of `const std::nothrow_t&` `x.a`; S66: and the
  // placement argument `place` of operator new[](std::size_t, void*) (into `pv`).
  bool newArgs(const TExpr& x, u32 bnd, u64* bv, u64& alignV, bool check = true, u32 place = NONE, Ptr* pv = nullptr) {
    u32 parts[4], np = 0;
    int kind[4];
    if (bnd != NONE) { parts[np] = bnd; kind[np++] = 0; }
    if (x.c != NONE) { parts[np] = x.c; kind[np++] = 1; }
    if (x.a != NONE) { parts[np] = x.a; kind[np++] = 2; }
    if (place != NONE) { parts[np] = place; kind[np++] = 3; }
    if (np >= 2 && x.seq == Seq::Unset && !cq) return undecided();   // [intro.execution]/16 in the constant mode
    bool rev = np >= 2 && x.seq == Seq::Reversed;
    for (u32 j = 0; j < np; j++) {
      u32 i = rev ? np - 1 - j : j;
      if (kind[i] == 0) {
        if (!evalInt(parts[i], Val(), Val(), *bv)) return false;
      } else if (kind[i] == 1) {
        if (!evalInt(parts[i], Val(), Val(), alignV)) return false;
      } else if (kind[i] == 3) {
        if (!evalPtr(parts[i], Val(), Val(), *pv)) return false;
      } else {
        Val v;
        if (!evalR(parts[i], Val(), Val(), v)) return false;
      }
    }
    if (check && x.c != NONE && !validAlignment(alignV))
      return ub("[new.delete.general]/1", "an alignment argument of an allocation function that is not a valid alignment value ([basic.align]/4: a non-negative integral power of two)");
    return true;
  }
  // Evaluate two unsequenced operands in the order semantic analysis recorded.
  template <class A, class B>
  bool unsequenced(Seq o, A evalA, B evalB) {
    if (o == Seq::Written) return unsequencedPair(evalA, evalB);
    if (o == Seq::Reversed) return unsequencedPair(evalB, evalA);
    // [intro.execution]/16: in an evaluation as a core constant expression, lexical order (S52: the constant mode runs
    // the program's snapshot before the sequencing step, whose unset orders it reads as written; MODEL.md 14)
    if (cq) return unsequencedPair(evalA, evalB);
    return undecided();
  }
  // Evaluate two operands that are unsequenced relative to each other, the first one first.
  // [intro.execution]/10: a side effect on a scalar that is unsequenced relative to another
  // side effect on it, or to a value computation using it, is undefined. The check does not
  // depend on which is evaluated first.
  template <class A, class B>
  bool unsequencedPair(A evalA, B evalB) {
    Vec<u64> r0 = reads, w0 = writes;
    reads = Vec<u64>();
    writes = Vec<u64>();
    bool good = evalA();
    Vec<u64> ra = reads, wa = writes;
    reads = Vec<u64>();
    writes = Vec<u64>();
    good = good && evalB();
    if (good) {
      bool conflict = false;
      for (u32 i = 0; i < wa.n && !conflict; i++) conflict = has(reads, wa[i]) || has(writes, wa[i]);
      for (u32 i = 0; i < writes.n && !conflict; i++) conflict = has(ra, writes[i]);
      if (conflict) good = ub("[intro.execution]/10", "unsequenced modification and access of an object");
    }
    for (u32 i = 0; i < ra.n; i++) r0.push(ra[i]);
    for (u32 i = 0; i < reads.n; i++) r0.push(reads[i]);
    for (u32 i = 0; i < wa.n; i++) w0.push(wa[i]);
    for (u32 i = 0; i < writes.n; i++) w0.push(writes[i]);
    free(ra.p); free(wa.p); free(reads.p); free(writes.p);
    reads = r0;
    writes = w0;
    return good;
  }

  // Indirection, [expr.unary.op]/1: the pointer must point to an object.
  bool derefPtr(const Ptr& p0, Loc& l) {
    // S68: the start of storage whose object a placement new-expression of another type replaced (canonStart)
    Ptr p = canonStart(p0);
    if (p.kind == PK::Null) return ub("[expr.unary.op]/1", "indirection through a null pointer");
    bool past = p.kind == PK::Elem ? p.idx >= p.bound : p.past;
    if (past) return ub("[expr.unary.op]/1", "indirection through a past-the-end pointer");
    // S68: the start of storage an allocation function call returned that holds no object: what implicit object creation
    // chooses for the operation that uses the lvalue (resolveAt); a request for zero size's undefined
    // ([basic.stc.dynamic.allocation]/2)
    if (p.kind == PK::Whole && p.pathN == 0 && p.alloc < allocs.n && allocs[p.alloc].live && allocs[p.alloc].noObj && allocs[p.alloc].call) {
      if (allocs[p.alloc].callN == 0)
        return ub("[basic.stc.dynamic.allocation]/2", "indirection through a pointer returned from a request for zero size");
      l.alloc = p.alloc;
      l.pathN = 0;
      return true;
    }
    if (!live(p.alloc)) return false;
    l.alloc = p.alloc;
    l.pathN = p.pathN;
    for (u32 i = 0; i < p.pathN; i++) l.path[i] = p.path[i];
    if (p.kind == PK::Elem) {
      if (l.pathN >= kMaxPath) return internal("array nesting too deep");
      l.path[l.pathN++] = p.idx;
      if (p.pathN == 0) markNeed(p.alloc, static_cast<u64>(p.idx) + 1);   // S73
    }
    return true;
  }

  // refLoc in Machine.lean (S54): the object a reference designates, without derefPtr's check of its storage
  // ([dcl.ref]/6's note); the accesses check it.
  bool refLoc(const Ptr& p0, Loc& l) {
    Ptr p = canonStart(p0);   // S68: as derefPtr
    if (p.kind == PK::Null) return ub("[expr.unary.op]/1", "indirection through a null pointer");
    bool past = p.kind == PK::Elem ? p.idx >= p.bound : p.past;
    if (past) return ub("[expr.unary.op]/1", "indirection through a past-the-end pointer");
    l.alloc = p.alloc;
    l.pathN = p.pathN;
    for (u32 i = 0; i < p.pathN; i++) l.path[i] = p.path[i];
    if (p.kind == PK::Elem) {
      if (l.pathN >= kMaxPath) return internal("array nesting too deep");
      l.path[l.pathN++] = p.idx;
    }
    return true;
  }

  // Address of an object, [expr.unary.op]/3: an array element or another object.
  Ptr addrOf(const Loc& l) {
    Ptr p;
    p.alloc = l.alloc;
    p.kind = PK::Whole;
    p.pathN = l.pathN;
    for (u32 i = 0; i < l.pathN; i++) p.path[i] = l.path[i];
    if (l.pathN == 0) return p;
    TypeId parent = typeAt(allocs[l.alloc].ty, l.path, l.pathN - 1);
    if (types[parent].kind != TyKind::Array) return p;
    p.kind = PK::Elem;
    p.pathN = l.pathN - 1;
    p.idx = l.path[l.pathN - 1];
    p.bound = types[parent].bound;
    return p;
  }
  // The path of the object a pointer points to, if it points to one.
  bool objectPath(const Ptr& p, Loc& out) const {
    if (p.kind == PK::Null || (p.kind == PK::Elem ? p.idx >= p.bound : p.past)) return false;
    out.alloc = p.alloc;
    out.pathN = p.pathN;
    for (u32 i = 0; i < p.pathN; i++) out.path[i] = p.path[i];
    if (p.kind == PK::Elem) out.path[out.pathN++] = p.idx;
    return true;
  }
  // The offset in its allocation of the address a pointer represents ([basic.compound]/3).
  u64 ptrOffset(const Ptr& p) const {
    TypeId root = allocs[p.alloc].ty;
    TypeId at = typeAt(root, p.path, p.pathN);
    u64 off = L.offsetOf(t, types, root, p.path, p.pathN);
    if (p.kind == PK::Elem) return off + p.idx * sizeOf(types[at].kind == TyKind::Array ? types[at].inner : at);
    return off + (p.past ? sizeOf(at) : 0);
  }
  // The type without its cv-qualifications, for similarity ([conv.qual]/2).
  TypeId unqual(TypeId ty) {
    const Type x = types[ty];
    switch (x.kind) {
      case TyKind::Ptr: return types.ptr(false, unqual(x.inner));
      case TyKind::Array: return types.array(false, unqual(x.inner), x.bound);
      case TyKind::Ref: return types.ref(false, unqual(x.inner), x.bound == 1);
      default: return ty;
    }
  }
  bool standardLayoutClass(TypeId ty) const {
    if (types[ty].kind != TyKind::Class) return false;
    const ClassLayout* c = L.cls(types[ty].cls);
    return c && c->standardLayout;
  }
  // `static_cast` from a pointer to void to a pointer to `to`, [expr.static.cast]/12: to an
  // object pointer-interconvertible with the one pointed to, if one has the type: a
  // standard-layout class object and its first non-static data member, transitively
  // ([basic.compound]/7).
  bool fromVoid(TypeId to, const Ptr& p0, Ptr& out) {
    // S68: the start of storage reused for an object of another type is the start of what is there now
    Ptr p = canonStart(p0);
    out = p;
    if (p.kind == PK::Null) return true;
    // S70 (voidPtrOk in Machine.lean): in the constant mode, [expr.const.core]/2's bullet: a pointer to an object whose type
    // is similar to the target's (NotConst::VoidPtr; before S70 not checked)
    if (cq) {
      Loc ol;
      if (!objectPath(p, ol) || !allocs[p.alloc].live ||
          !overload::similar(types, unqual(typeAt(allocs[p.alloc].ty, ol.path, ol.pathN)), unqual(to)))
        return notConst(NotConst::VoidPtr);
    }
    u64 al = alignOf(to);
    // S67: storage an allocation function call returned (fromVoid in Machine.lean): holding the object a placement
    // new-expression created at its start, the storage's alignment and an object of the target type pointer-interconvertible
    // with the one pointed to, else a stop; S68: holding no object, the pointer to the start, which a use resolves
    // (resolveAt, startForArith); its start holding objects, the object of the target type there, an array's first element,
    // or pointer-interconvertible with it, else the pointer to the start
    const Alloc& ca = allocs[p.alloc];
    // S70: the region of a non-allocating call before implicit object creation chose: its start's alignment (alignCase)
    if (ca.call && ca.live && ca.view) {
      u32 r = ca.region != NONE ? ca.region : p.alloc;
      if (alignCase(storageBaseAlign(allocs[r]), al, ca.regionOff) != 0)
        return stop("unspecified",
                    "a pointer converted from void* to a type whose alignment the address may not satisfy [expr.static.cast]/12");
      return true;
    }
    if (ca.call && ca.live && ca.noObj) {
      if (ca.storageAlign() < al)
        return stop("unspecified",
                    "a pointer converted from void* to a type whose alignment the address may not satisfy [expr.static.cast]/12");
      return true;
    }
    // S70: a non-allocating call's region holding the objects implicit object creation chose: aligned as its start is
    if (ca.call && (ca.region != NONE ? alignCase(storageBaseAlign(allocs[ca.region]), al, ca.regionOff + ptrOffset(p)) != 0
                                      : (ptrOffset(p) % al != 0 || ca.storageAlign() < al)))
      return stop("unspecified",
                  "a pointer converted from void* to a type whose alignment the address may not satisfy [expr.static.cast]/12");
    if (ca.call && ca.live && p.kind == PK::Whole && !p.past && p.pathN == 0) {
      TypeId root = ca.ty, want = unqual(to);
      if (unqual(root) == want) return true;
      // S73: the objects at the start a pointer to it can point to (startObjs, which begins with the former list)
      Loc f{p.alloc, {}, 0};
      // S84: only objects within the active members of the unions on their paths (activeAlong)
      if (findStart(root, f, want, false, false, false, true)) {
        if (f.pathN != 0) markArith(p.alloc);   // S71
        out = addrOf(f);
      }
      return true;
    }
    // an address that does not satisfy the alignment of the type gives an unspecified pointer
    // value; that of an allocation with a weaker alignment depends on where it is
    // S75: an array new-expression's array object's start aligned as the policy guarantees it (storageBaseAlign)
    bool mis;
    if (allocs[p.alloc].dynamic && allocs[p.alloc].arrayNew) {
      u64 base = storageBaseAlign(allocs[p.alloc]), g = base < al ? base : al;
      mis = (g != 0 && ptrOffset(p) % g != 0) || al > base;
    } else
      mis = ptrOffset(p) % al != 0 || alignOf(allocs[p.alloc].ty) < al;
    if (!ca.call && mis)
      return stop("unspecified",
                  "a pointer converted from void* to a type whose alignment the address may not satisfy [expr.static.cast]/12");
    Loc l;
    if (!objectPath(p, l)) return true;
    TypeId root = allocs[p.alloc].ty;
    // up through members of unions, and base class subobjects and first members of
    // standard-layout classes
    while (l.pathN > 0 && (unionAt(l, l.pathN - 1) || interKid(typeAt(root, l.path, l.pathN - 1), l.path[l.pathN - 1])))
      l.pathN--;
    // S84: only objects within the active members of the unions on their paths (activeAlong): a member of a union that is not active
    // is no object b ([expr.static.cast]/12), so the pointer value is unchanged
    if (findInterconvertible(l, root, unqual(to), 1000, false, true)) out = addrOf(l);
    else if (allocs[p.alloc].call)
      return stop("not in the reference yet", "a pointer converted from void* to a type of which no object pointer-interconvertible with the object it points to exists, in storage an allocation function returned, where implicit object creation could have created one ([intro.object]/14, /16), is not in the reference yet");
    return true;
  }
  // Whether the subobject `k` of a standard-layout class object of type `ty` is
  // pointer-interconvertible with it ([basic.compound]/7): each of its base class subobjects and its
  // first non-static data member, unless that is a bit-field (interKids in Machine.lean).
  bool interKid(TypeId ty, u32 k) const {
    if (!standardLayoutClass(ty)) return false;
    const ClassLayout* c = L.cls(types[ty].cls);
    if (c->isUnion) return false;
    u32 first = c->nbases;
    return k < c->nbases || (k == first && first < c->membersN && L.width(*c, first) == 0);
  }
  // interconvertible in Machine.lean: the objects pointer-interconvertible with the one at `l` ([basic.compound]/5): up while the
  // enclosing object is a union or a standard-layout class of which it is a base class subobject or the first member, then down
  // from there (interDown), in that order. S74: viewTarget's search, which before S74 went down from `l` only (a disagreement with
  // the reference, which went up first: the argument a pointer to a standard-layout class's first member, an access through the
  // class stopped here).
  void interconvertibleAll(TypeId root, const Loc& l, Vec<Loc>& out) {
    Loc top = l;
    while (top.pathN > 0) {
      u32 k = top.path[top.pathN - 1];
      TypeId pt = typeAt(root, top.path, top.pathN - 1);
      if (types[pt].kind != TyKind::Class) break;
      const ClassLayout* c = L.cls(types[pt].cls);
      if (!c) break;
      if (!(c->isUnion || interKid(pt, k))) break;
      top.pathN--;
    }
    interDown(root, top, out, 1000);
  }
  // The first object, in the order `interconvertible` in Machine.lean lists them, of type `want`
  // pointer-interconvertible with the one at `l` going down: each member of a union, the first
  // member of a standard-layout class; a bit-field has no address ([class.bit]/3).
  // S70 (`byValue`): an object of a scalar type type-accessible through `want` by its value instead (typeAccess's Value).
  bool findInterconvertible(Loc& l, TypeId root, TypeId want, u32 fuel, bool byValue = false, bool activeOnly = false) {
    if (fuel == 0) return false;
    TypeId at = typeAt(root, l.path, l.pathN);
    bool act = !activeOnly || activeAlong(l);   // S84
    if (!byValue && unqual(at) == want && act) return true;
    if (byValue && types[at].kind != TyKind::Class && types[at].kind != TyKind::Array && typeAccess(want, at) == TypeAccess::Value &&
        act)
      return true;
    if (types[at].kind != TyKind::Class || l.pathN >= kMaxPath) return false;
    const ClassLayout* c = L.cls(types[at].cls);
    if (!c) return false;
    if (c->isUnion) {
      for (u32 k = 0; k < c->membersN; k++) {
        if (L.width(*c, k) != 0) continue;
        l.path[l.pathN++] = k;
        if (findInterconvertible(l, root, want, fuel - 1, byValue, activeOnly)) return true;
        l.pathN--;
      }
      return false;
    }
    if (!c->standardLayout) return false;
    for (u32 k = 0; k < c->membersN && k <= c->nbases; k++) {
      if (!interKid(at, k)) continue;
      l.path[l.pathN++] = k;
      if (findInterconvertible(l, root, want, fuel - 1, byValue, activeOnly)) return true;
      l.pathN--;
    }
    return false;
  }

  // startPtrAs in Machine.lean (S68): a pointer to the start of storage an allocation function call returned, as a pointer
  // to `ty` for a derived-to-base conversion or a static_cast to a derived class: the object of that type there (resolveAt,
  // with implicit object creation's choice where it holds no object if `choose`, else a stop).
  // S71: `derived` (NONE for a derived-to-base conversion) the derived class of a static_cast, whose object implicit object
  // creation's choice gives (implicitChoose), undefined for one that is not an implicit-lifetime class ([expr.static.cast]/11).
  bool startPtrAs(Ptr& p, TypeId ty, TypeId derived) {
    p = canonStart(p);
    if (p.kind != PK::Whole || p.past || p.pathN != 0 || p.alloc >= allocs.n) return true;
    if (!allocs[p.alloc].call || !allocs[p.alloc].live) return true;
    if (allocs[p.alloc].noObj && allocs[p.alloc].view && derived != NONE)
      return stop("not in the reference yet", "a static_cast to a derived class of a pointer to the start of storage an allocation function returned holding no object, whose objects implicit object creation chooses, is not in the reference yet");
    if (allocs[p.alloc].noObj && !allocs[p.alloc].view && derived != NONE) {
      const ClassLayout* c = types[derived].kind == TyKind::Class ? L.cls(types[derived].cls) : nullptr;
      if (types[derived].kind == TyKind::Class && !(c && c->implicitLifetime && !c->dynamic))
        return ub("[expr.static.cast]/11, [intro.object]/13", "a static_cast to a derived class that is not an implicit-lifetime class ([class.prop]/8) of a pointer to the start of storage an allocation function returned holding no object a new-expression created: implicit object creation creates no object of the derived class there, so the pointer does not point to a base class subobject of one");
      if (!implicitChoose(p.alloc, derived, false)) return false;
    }
    Loc l{p.alloc, {}, 0};
    if (!resolveAt(l, ty)) return false;
    p = addrOf(l);
    return true;
  }
  // implicitAround in Machine.lean (S68): the scalar object a placement new-expression created first at the start of storage
  // an allocation function call returned, on pointer arithmetic from it: the first element of the maximal array of its type
  // implicit object creation may have created there ([intro.object]/2, /16), the other elements' values indeterminate.
  bool implicitAround(u32 a) {
    TypeId U = unqual(allocs[a].ty);
    u64 n = allocs[a].callN, sz = sizeOf(U), cnt = n / sz;
    u64 per = L.cellCount(types, U);
    if (static_cast<unsigned __int128>(cnt) * per > 1048576)
      return stop("limit", "the array of objects implicit object creation creates in the storage an allocation function returned exceeds the machine's capacity");
    TypeId aty = types.array(false, U, static_cast<u32>(cnt));
    Vec<TypeId> tys;
    L.cellTypes(types, aty, tys);
    u32 from = cells.n, oldFrom = allocs[a].cellFrom, oldN = allocs[a].cellN;
    for (u32 i = 0; i < tys.n; i++) {
      Cell c = i < oldN ? cells[oldFrom + i] : Cell{false, Val(), true};
      cells.push(c);
    }
    Alloc& b = allocs[a];
    b.ty = aty;
    b.cellFrom = from;
    b.cellN = tys.n;
    free(tys.p);
    L.cellBits(types, aty, 0, cellW, cellLoc);
    b.implicit = true;
    b.arith = b.placedFirst = true;   // S71
    return true;
  }
  // classAround in Machine.lean (S71): the array the object of class type a placement new-expression created first at the start
  // of an allocation function call's storage is the first element of, made at pointer arithmetic from it: an allocation of
  // its own (Alloc::aroundOf), element 0 this allocation's object. `b` NONE for a stop.
  bool classAround(u32 a, u32& b, u32& m) {
    b = NONE;
    Alloc& al0 = allocs[a];
    if (al0.around != NONE) {
      b = al0.around;
      m = types[allocs[b].ty].bound;
      return true;
    }
    if (!al0.call || types[unqual(al0.ty)].kind != TyKind::Class) return true;
    if (!al0.live || al0.noObj || al0.implicit || al0.isConst || al0.constNew || al0.reuses != NONE || al0.reusedBy != NONE ||
        al0.regions != NONE || al0.region != NONE || al0.view || al0.ended != NONE || al0.vacant != NONE)
      return true;
    CState st;
    if (stateOf(Loc{a, {}, 0}, st) && st != CState::Constructed) return true;
    TypeId U = unqual(al0.ty);
    Vec<u32> ps;
    if (!elemUnbegun(U, ps)) {
      free(ps.p);
      return true;
    }
    u64 sz = sizeOf(U);
    if (sz == 0) {
      free(ps.p);
      return true;
    }
    u64 cnt = al0.callN / sz;
    if (static_cast<unsigned __int128>(cnt) * L.cellCount(types, U) > 1048576 ||
        static_cast<unsigned __int128>(cnt) * countPaths(ps) > 1048576) {
      free(ps.p);
      return stop("limit", "the array of objects implicit object creation creates in the storage an allocation function returned exceeds the machine's capacity");
    }
    TypeId aty = types.array(false, U, static_cast<u32>(cnt));
    Vec<TypeId> tys;
    L.cellTypes(types, aty, tys);
    Alloc nb{};
    nb.ty = aty;
    nb.live = true;
    nb.cellFrom = cells.n;
    nb.cellN = tys.n;
    for (u32 i = 0; i < tys.n; i++) cells.push(Cell{false, Val(), true});
    free(tys.p);
    L.cellBits(types, aty, 0, cellW, cellLoc);
    nb.implicit = nb.arith = nb.placedFirst = true;
    nb.aroundOf = a;
    allocs.push(nb);
    b = allocs.n - 1;
    allocs[a].around = b;
    addUnbegun(b, ps, 1, cnt);
    free(ps.p);
    m = static_cast<u32>(cnt);
    return true;
  }
  // aroundPtr in Machine.lean (S71): a pointer to the first element of such an array is the pointer to the storage's start.
  Ptr aroundPtr(const Ptr& p) const {
    if (p.kind == PK::Elem && p.pathN == 0 && p.idx == 0 && p.alloc < allocs.n && allocs[p.alloc].aroundOf != NONE) {
      Ptr q;
      q.kind = PK::Whole;
      q.alloc = allocs[p.alloc].aroundOf;
      return q;
    }
    return p;
  }
  // aroundNorm in Machine.lean (S71): for subtraction and comparison, a pointer into such an object as one into element 0.
  Ptr aroundNorm(const Ptr& p) const {
    if (p.kind == PK::Null || p.alloc >= allocs.n || allocs[p.alloc].around == NONE) return p;
    u32 b = allocs[p.alloc].around;
    Ptr q = p;
    q.alloc = b;
    if (p.kind == PK::Whole && p.pathN == 0) {
      q.kind = PK::Elem;
      q.idx = p.past ? 1 : 0;
      q.bound = types[allocs[b].ty].bound;
      q.past = false;
      return q;
    }
    if (p.pathN >= kMaxPath) return p;
    for (u32 i = p.pathN; i > 0; i--) q.path[i] = p.path[i - 1];
    q.path[0] = 0;
    q.pathN = p.pathN + 1;
    return q;
  }
  // startForArith in Machine.lean (S68): the pointer `p` of type "pointer to `ety`" for arithmetic adding a nonzero offset
  // where it points to the start of storage an allocation function call returned: holding no object, implicit object
  // creation's choice and the first element of the array chosen; holding an array implicit object creation created, its
  // first element if of type `ety`, or an object of that type pointer-interconvertible with it, else a stop; holding the
  // scalar of type `ety` a placement new-expression created first, the array it may be the first element of. `ety` NONE: a
  // subscript semantic analysis made, never of such a pointer.
  bool startForArith(Ptr& p, TypeId ety, bool nonzero) {
    if (ety == NONE || !nonzero || p.kind != PK::Whole || p.past || p.pathN != 0 || p.alloc >= allocs.n) return true;
    if (!allocs[p.alloc].call || !allocs[p.alloc].live) return true;
    // S70: the region of a non-allocating call: the empty set's pointer argument, or the array chosen there (viewChoose)
    if (allocs[p.alloc].view) {
      Ptr q;
      int r = viewChoose(p.alloc, ety, true, q);
      if (r < 0) return false;
      if (r == 1) {
        p = q;
        return true;
      }
    }
    const Alloc& al = allocs[p.alloc];
    TypeId T = unqual(ety);
    auto first = [&] {
      p.kind = PK::Elem;
      p.idx = 0;
      p.bound = arrayLen(allocs[p.alloc].ty);
    };
    if (al.noObj) {
      if (!implicitChoose(p.alloc, ety, true)) return false;
      first();
      return true;
    }
    const Type rt = types[al.ty];
    if (rt.kind == TyKind::Array) {
      if (!al.implicit) return true;
      if (unqual(rt.inner) == T) {
        markArith(p.alloc);   // S71
        first();
        return true;
      }
      // S73: among the objects at the start (startObjs; before S73 those pointer-interconvertible with the first element)
      Loc f{p.alloc, {}, 0};
      if (findStart(al.ty, f, T, false, true)) {
        markArith(p.alloc);
        p = addrOf(f);
        return true;
      }
      // S71: the choice revised to the maximal array of the pointer's type (implicitRevise)
      bool done;
      if (!implicitRevise(p.alloc, ety, true, done)) return false;
      if (done) {
        first();
        return true;
      }
      return arithNone(allocs[p.alloc], unqual(rt.inner), T);
    }
    if (rt.kind == TyKind::Class) {
      // S71: an object of class type a placement new-expression created first there (classAround)
      if (unqual(al.ty) == T) {
        u32 b, m;
        if (!classAround(p.alloc, b, m)) return false;
        if (b != NONE) {
          p.kind = PK::Elem;
          p.alloc = b;
          p.idx = 0;
          p.bound = m;
        }
        return true;
      }
      // S73: an object of the pointer's type at the start of that object (its first member, startObjs), which the pointer
      // points to under every choice
      Loc f{p.alloc, {}, 0};
      if (findStart(al.ty, f, T, false, true)) {
        p = addrOf(f);
        return true;
      }
      return arithNone(al, unqual(al.ty), T);
    }
    // S73: not after a reuse (Alloc::reuses): the object a placement new-expression created anew there is no element of an array
    // implicit object creation created (since S68 made one)
    if (unqual(al.ty) == T && !al.isConst && !al.constNew && al.states == NONE && al.ended == NONE && al.vacant == NONE &&
        al.reuses == NONE) {
      if (!implicitAround(p.alloc)) return false;
      first();
      return true;
    }
    if (unqual(al.ty) == T) return true;
    return arithNone(al, unqual(al.ty), T);
  }
  // arithNone in Machine.lean (S73): pointer arithmetic on a pointer of type "pointer to `T`" to the start of the storage `al` of
  // an allocation function call where no object of a type similar to `T` is at the start: undefined where kEmpty says so, else a
  // stop.
  bool arithNone(const Alloc& al, TypeId here, TypeId T) {
    TypeId H;
    u64 need;
    bool hAccess;
    startUse(al, here, H, need, hAccess);
    if (kEmpty(false, hAccess, H, need, T))
      return ub("[expr.add]/4, /6, [intro.object]/10", "pointer arithmetic on a pointer to the start of the storage an allocation function returned, of a type no object there can be similar to, given the earlier operations: the object they used there is neither nested within such an object nor contains it, or is not an element of an array of as many elements as they used");
    if (const char* w = reviseCase(al, here))
      return reviseStop("pointer arithmetic on a pointer to the start of storage an allocation function returned, of another type than the objects implicit object creation created there,", w);
    return stop("not in the reference yet", "pointer arithmetic on a pointer to the start of storage an allocation function returned, of another type than the objects implicit object creation created there, is not in the reference yet");
  }
  // Pointer arithmetic, [expr.add]/4. `k` is the signed offset; `huge` means it does not
  // fit, which is always outside the array. S68: on a pointer of type "pointer to `ety`" (startForArith).
  // addSimilar in Machine.lean (S70): [expr.add]/6, the pointer's type `ety` against the array element type of the array it
  // points into or past, or the type of the object that is not an array element; char or unsigned char a stop.
  bool addSimilar(const Ptr& p, TypeId ety) {
    if (p.kind == PK::Null) return true;
    // the start of storage an allocation function call returned, which each use reads by its type (resolveAt, startForArith)
    if (p.kind == PK::Whole && p.pathN == 0 && allocs[p.alloc].call) return true;
    TypeId et = typeAt(allocs[p.alloc].ty, p.path, p.pathN);
    if (p.kind == PK::Elem && types[et].kind == TyKind::Array) et = types[et].inner;
    if (overload::similar(types, unqual(ety), unqual(et))) return true;
    if (accessChar(types, unqual(ety)))
      return stop("not in the reference yet", "pointer arithmetic on a pointer to char or unsigned char into or past an object of another type, which steps through its object representation ([expr.add]/6, [basic.lval]/11), is not in the reference yet");
    return ub("[expr.add]/6", "pointer arithmetic on a pointer to a type not similar to the type of the array element, or the object, it points to or past");
  }
  bool ptrAdd(Ptr p0, long long k, bool huge, TypeId ety, Ptr& out) {
    Ptr p = canonStart(p0);
    if (!startForArith(p, ety, huge || k != 0)) return false;
    if (ety != NONE && !addSimilar(p, ety)) return false;
    out = p;
    if (p.kind == PK::Null) {
      if (k == 0 && !huge) return true;
      return ub("[expr.add]/4", "arithmetic on a null pointer");
    }
    if (p.kind == PK::Elem) {
      long long j = static_cast<long long>(p.idx) + k;
      if (huge || j < 0 || j > static_cast<long long>(p.bound))
        return ub("[expr.add]/4", "pointer arithmetic outside the array");
      out.idx = static_cast<u32>(j);
      if (p.pathN == 0) markNeed(p.alloc, static_cast<u64>(j));   // S73
      out = aroundPtr(out);   // S71
      return true;
    }
    long long j = (p.past ? 1 : 0) + k;
    // S67 (inCallStorage in Machine.lean): the object at the start of an allocation function's storage, perhaps an element of
    // an array implicit object creation created there; S73: not after a reuse (Alloc::reuses), a complete object then
    if ((huge || j != 0) && p.pathN == 0 && allocs[p.alloc].call && allocs[p.alloc].reuses == NONE)
      return stop("not in the reference yet", "pointer arithmetic from the object a placement new-expression created at the start of storage an allocation function returned, which implicit object creation may have made an element of an array object ([intro.object]/2, /13, /16), is not in the reference yet");
    if (huge || (j != 0 && j != 1)) return ub("[expr.add]/4", "pointer arithmetic outside the object");
    out.past = j == 1;
    return true;
  }

  // Pointer subtraction, [expr.add]/5.
  // normStart in Machine.lean (S68): a pointer to the start of storage an allocation function call returned, for subtraction
  // and comparison: where an implicitly created array is there, the pointer to its first element; reused, the start of what
  // is there (canonStart).
  Ptr normStart(const Ptr& p0) const {
    Ptr p = aroundNorm(canonStart(p0));   // S71
    if (p.kind == PK::Whole && !p.past && p.pathN == 0 && p.alloc < allocs.n && allocs[p.alloc].implicit &&
        types[allocs[p.alloc].ty].kind == TyKind::Array) {
      p.kind = PK::Elem;
      p.idx = 0;
      p.bound = types[allocs[p.alloc].ty].bound;
    }
    return p;
  }
  bool ptrDiff(const Ptr& p0, const Ptr& q0, long long& out) {
    Ptr p = normStart(p0), q = normStart(q0);
    if (p.kind == PK::Null && q.kind == PK::Null) { out = 0; return true; }
    if (p.kind == PK::Elem && q.kind == PK::Elem) {
      if (!samePath(p, q)) return ub("[expr.add]/5", "subtraction of pointers into different arrays");
      out = static_cast<long long>(p.idx) - static_cast<long long>(q.idx);
      return true;
    }
    if (p.kind == PK::Whole && q.kind == PK::Whole && samePath(p, q)) {
      out = (p.past ? 1 : 0) - (q.past ? 1 : 0);
      return true;
    }
    return ub("[expr.add]/5", "subtraction of pointers to different objects");
  }

  static bool cmp(CmpOp op, long long a, long long b) {
    switch (op) {
      case CmpOp::Lt: return a < b;
      case CmpOp::Gt: return a > b;
      case CmpOp::Le: return a <= b;
      case CmpOp::Ge: return a >= b;
      case CmpOp::Eq: return a == b;
      case CmpOp::Ne: return a != b;
    }
    return false;
  }

  // [expr.rel]/4: for unequal pointers into one allocation, whether `p` is required to
  // compare less than `q`: elements of one array (a past-the-end pointer being element n) by
  // subscript, and different members of one object, or subobjects of them, by declaration
  // order. False where neither is required to compare greater.
  bool ptrOrder(const Ptr& p, const Ptr& q, bool& less) const {
    if (p.kind == q.kind && samePath(p, q)) {
      less = p.kind == PK::Elem ? p.idx < q.idx : !p.past && q.past;
      return true;
    }
    Loc a, b;
    if (!objectPath(p, a) || !objectPath(q, b)) return false;
    for (u32 i = 0; i < a.pathN && i < b.pathN; i++)
      if (a.path[i] != b.path[i]) {
        // not where the members are of a union, nor between a base class subobject, which is
        // not a member, and a member (a virtual base class subobject neither, after the members)
        if (unionAt(a, i) || a.path[i] < basesAt(a, i) || b.path[i] < basesAt(a, i)) return false;
        if (a.path[i] >= membersAt(a, i) || b.path[i] >= membersAt(a, i)) return false;
        less = a.path[i] < b.path[i];
        return true;
      }
    return false;
  }
  // The string literal object of the constant mode an allocation is (State.cstrs), if any.
  const ConstStr* constStrOf(u32 a) const {
    for (u32 i = 0; cq && i < cstrs.n; i++)
      if (cstrs[i].alloc == a) return &cstrs[i];
    return nullptr;
  }
  // In the constant mode (S53; constStr in Machine.lean): the allocation of a string literal object, the TK::StrLit
  // expression `e`'s units: one an evaluation of the string-literal within the evaluation creates (a new one for each
  // evaluation, [lex.string]/9), or one a constant value from outside the evaluation designates (`isOutside`, a new
  // one for each conversion: which evaluation gave it is not recorded, MODEL.md 9.2 [I]).
  u32 constStr(u32 e, bool isOutside, u32 ev = NONE) {
    const TExpr& x = prog.exprs[e];
    // S54: one allocation per identity of an evaluation of a string-literal
    if (ev != NONE)
      for (u32 i = 0; i < cstrs.n; i++)
        if (cstrs[i].ev == ev) {
          const TExpr& y = prog.exprs[cstrs[i].e];
          if (y.basic == x.basic && y.argsN == x.argsN) return cstrs[i].alloc;
        }
    Alloc a{strType(x.basic, x.argsN), true, cells.n, x.argsN};
    a.isConst = true;   // [lex.string]/1: an array of const elements, a const object ([dcl.type.cv]/4)
    for (u32 k = 0; k < x.argsN; k++) {
      cells.push(Cell{true, intVal(convert(x.basic, prog.units[x.argsFrom + k]))});
      cellW.push(0);
      cellLoc.push(k);
    }
    allocs.push(a);
    cstrs.push(ConstStr{allocs.n - 1, e, isOutside, ev});
    return allocs.n - 1;
  }
  // The index of the element a pointer into a string literal object points to or past (ptrIndex in Machine.lean).
  static u32 ptrIndex(const Ptr& p) { return p.kind == PK::Elem ? p.idx : p.kind == PK::Whole && p.past ? 1 : 0; }
  // couldOverlap in Machine.lean: whether one string literal object could hold the units of `x` and of `y` with the
  // element `i` of the first and `j` of the second at one offset ([lex.string]/9, [intro.object]/9; S53).
  bool couldOverlap(const TExpr& x, const TExpr& y, u32 i, u32 j) const {
    return couldOverlapUnits(prog.units.p + x.argsFrom, x.argsN, prog.units.p + y.argsFrom, y.argsN, i, j);
  }
  // [expr.const.core]/2's bullet on pointers to potentially non-unique objects (S53; nonUnique in Machine.lean): two
  // string literal objects of the constant mode, each an evaluation of its own; one a value from outside designates,
  // not in the reference yet ([I]); of different element types, which may have the same address, not in the reference
  // yet.
  bool nonUnique(const ConstStr& a, const ConstStr& b, u32 i, u32 j) {
    const TExpr& x = prog.exprs[a.e];
    const TExpr& y = prog.exprs[b.e];
    if (x.basic != y.basic)
      return notConst(NotConst::NotYet, "an equality comparison of pointers into string literal objects of different element types, which may have the same address ([intro.object]/9)");
    if (!couldOverlap(x, y, i, j)) return true;
    if ((a.outside && a.ev == NONE) || (b.outside && b.ev == NONE))
      return notConst(NotConst::NotYet, "an equality comparison of pointers into string literal objects whose values come from outside the evaluation, which constant evaluation does not know to be associated with one evaluation of a string-literal ([basic.compound]/4)");
    return notConst(NotConst::NonUnique);
  }
  // Pointer comparison, [expr.eq]/4 and [expr.rel]/4, /5.
  bool ptrCmp(CmpOp op, const Ptr& p0, const Ptr& q0, bool& out) {
    // S68: the start of storage whose objects implicit object creation created, or reused for an object of another type
    Ptr p = normStart(p0), q = normStart(q0);
    // S56: in the constant mode, the addresses of type_info objects compare as constant evaluation compares them
    for (u32 i = 0; i < ctinfos.n; i++)
      if ((p.kind != PK::Null && p.alloc == ctinfos[i].alloc) || (q.kind != PK::Null && q.alloc == ctinfos[i].alloc))
        return notConst(NotConst::NotYet, "a comparison of the addresses of type_info objects (one object per type is the implementation's policy, component 12)");
    // S56: the address of the unspecified object a reference not usable is treated as binding to (S41's reading)
    if ((p.kind != PK::Null && isUnspec(p.alloc)) || (q.kind != PK::Null && isUnspec(q.alloc))) return notConst(NotConst::UnknownRef);
    auto pastEnd = [](const Ptr& x) { return x.kind == PK::Elem ? x.idx == x.bound : x.kind == PK::Whole && x.past; };
    bool same;
    if (samePtr(p, q)) same = true;
    else if (p.kind == PK::Null || q.kind == PK::Null) same = false;
    // [expr.eq]/4: pointers that represent the same address compare equal
    else if (p.alloc == q.alloc) same = ptrOffset(p) == ptrOffset(q);
    // S68: one region of storage an allocation function call returned, reused for an object of another type
    // S69: or a region of a storage root's storage (Alloc::region): the offsets in the root's storage
    else if (storageRoot(p.alloc) == storageRoot(q.alloc)) {
      u32 r;
      u64 bp, bq;
      regionBase(p.alloc, r, bp);
      regionBase(q.alloc, r, bq);
      same = bp + ptrOffset(p) == bq + ptrOffset(q);
    }
    else {
      // [expr.const.core]/2 in the constant mode (S53): two string literal objects of the evaluation
      const ConstStr* x = constStrOf(p.alloc);
      const ConstStr* y = constStrOf(q.alloc);
      if (x && y && (op == CmpOp::Eq || op == CmpOp::Ne) && !nonUnique(*x, *y, ptrIndex(p), ptrIndex(q))) return false;
      // [expr.eq]/4.1: one pointer represents the address of a complete object, the other the address past the end of
      // another complete object: the result is unspecified (S53: before, any past-the-end pointer against a pointer
      // into another object, which [expr.eq]/4.3 makes unequal unless it represents the address of that complete object)
      u64 xo = ptrOffset(p), yo = ptrOffset(q);
      if ((xo == 0 && pastEnd(q) && yo == sizeOf(allocs[q.alloc].ty)) || (yo == 0 && pastEnd(p) && xo == sizeOf(allocs[p.alloc].ty)))
        return stop("unspecified", "comparison of a pointer past the end of a complete object with the address of another complete object [expr.eq]/4");
      same = false;
    }
    if (op == CmpOp::Eq || op == CmpOp::Ne) {
      out = op == CmpOp::Eq ? same : !same;
      return true;
    }
    // [expr.rel]/5: pointers that compare equal
    if (same) {
      out = op == CmpOp::Le || op == CmpOp::Ge;
      return true;
    }
    if (p.kind == PK::Null || q.kind == PK::Null)
      return stop("unspecified", "relational comparison of unrelated pointers [expr.rel]/4");
    if (p.alloc != q.alloc)
      return stop("unspecified", "relational comparison of pointers to different objects [expr.rel]/4");
    bool less;
    if (!ptrOrder(p, q, less))
      return stop("unspecified", "relational comparison of pointers not ordered by [expr.rel]/4");
    out = less ? op == CmpOp::Lt || op == CmpOp::Le : op == CmpOp::Gt || op == CmpOp::Ge;
    return true;
  }

  u64 convert(Basic to, u64 v) const { return convertBits(t, to, v); }
  // An undefined operation of the shared integer arithmetic stops the machine.
  bool lift(bool ok, const Undefined& u) { return ok || ub(u.rule, u.what); }

  // The type_info object of type `t` ([expr.typeid]/1; typeInfoLoc in Machine.lean): the object of
  // Program::typeInfos semantic analysis decided for it, allocated at the program's start.
  // constTypeInfo in Machine.lean (S56): in the constant mode, the type_info object of type `t`, an allocation of the
  // implementation's std::type_info made the first time, a const object whose record of the dynamic type is its class's
  // after its construction (dynRecords).
  bool constTypeInfo(TypeId t, Loc& l) {
    for (u32 i = 0; i < ctinfos.n; i++)
      if (ctinfos[i].ty == t) {
        l = Loc{ctinfos[i].alloc, {}, 0};
        return true;
      }
    lookup::ClassId ti;
    if (!cq->typeInfoClass(ti)) return internal("a typeid without the implementation's std::type_info");
    u32 a = allocRaw(types.classT(ti), false);
    setConst(a);
    ctinfos.push(CTypeInfo{t, a});
    l = Loc{a, {}, 0};
    dynRecords(l, types.classT(ti));
    return true;
  }
  bool typeInfoLoc(TypeId t, Loc& l) {
    // S56: in the constant mode, the evaluation's object of the type (constTypeInfo)
    if (cq) return constTypeInfo(t, l);
    for (u32 k = 0; k < prog.typeInfos.n; k++)
      if (prog.typeInfos[k] == t) {
        for (u32 i = 0; i < globals.n; i++)
          if (globals[i].obj == Obj::ofTypeInfo(k)) {
            l = Loc{globals[i].alloc, {}, 0};
            return true;
          }
        return internal("a type_info object without its allocation");
      }
    return internal("no type_info object of the type");
  }
  // typeid of a glvalue of the polymorphic class `cls` at the address `p` ([expr.typeid]/4; typeidClass in
  // Machine.lean): the class of the most derived object, which the record of its dynamic type gives, with
  // dynCastPtr's checks: an object of its class within its lifetime or its period of construction or
  // destruction ([basic.life]/8), and for the innermost object under construction or destruction of its
  // lattice [class.base.init]/18 and [class.cdtor]/5.
  bool typeidClass(lookup::ClassId cls, const Ptr& p, lookup::ClassId& out) {
    auto outside = [&] {
      return ub("[expr.typeid]/4, [basic.life]/8",
                "the operand of typeid refers to an object outside its lifetime that is not under construction or destruction");
    };
    auto notType = [&] { return ub("[expr.typeid]/4", "the operand of typeid does not refer to an object of its type"); };
    if (p.kind == PK::Null) return ub("[expr.unary.op]/1", "the operand of typeid does not refer to an object");
    Loc l;
    if (!objectPath(p, l)) return notType();
    if (l.alloc >= allocs.n) return internal("bad allocation");
    if (!allocs[l.alloc].live) return outside();
    TypeId at = typeAt(allocs[l.alloc].ty, l.path, l.pathN);
    if (types[at].kind != TyKind::Class || types[at].cls != cls) return notType();
    // in the constant mode (S56), [expr.const.core]/2: a typeid on a glvalue that refers to an object whose dynamic type is
    // constexpr-unknown (as for dynCastPtr)
    if (int unk = cq ? dynUnknownAt(l.alloc) : 0) return notConst(unk == 1 ? NotConst::DynUnknown : NotConst::DynUnknownVia);
    // S74: as dynCastPtr ([basic.life]/8)
    if (int ec = endedCase(l)) return ec == 2 ? partlyStop() : outside();
    CState s;
    if (stateOf(l, s) && (s == CState::Unconstructed || s == CState::Destructed)) return outside();
    lookup::ClassId d{};
    DynPhase ph;
    Ptr q;
    Loc o;
    if (!readDyn(l, d, ph, q, &o)) return outside();
    Vec<Loc> locs;
    Vec<lookup::ClassId> cs;
    if (!latticeOf(l, locs, cs)) {
      free(locs.p);
      free(cs.p);
      return internal("a typeid of an object of a class type in no lattice");
    }
    bool good = true;
    u32 w;
    CState st;
    if (innermost(locs, cs, w, st)) {
      if (st == CState::Started)
        good = ub("[class.base.init]/18", "a typeid performed before the mem-initializers for base classes have completed");
      else if (!derivesFrom(cs[w], cls))
        good = ub("[class.cdtor]/5",
                  "the operand of typeid refers to the object under construction or destruction and its static type is neither the constructor's or destructor's class nor one of its bases");
      else if (!isBaseOrSelf(locs[w], cs[w], l))
        good = ub("[class.cdtor]/5",
                  "the operand of typeid refers to a base class subobject of the complete object of the object under construction or destruction, not to it or a base class subobject of it");
      else if (!(d == cs[w]) || !samePathLoc(o, locs[w]))
        good = internal("a record of the dynamic type that does not hold the object under construction or destruction");
    } else if (!samePathLoc(o, locs[0])) {
      good = internal("a record of the dynamic type that does not hold the most derived object");
    }
    free(locs.p);
    free(cs.p);
    if (!good) return false;
    out = d;
    return true;
  }
  bool lookupVar(Obj id, bool global, u32& a) {
    if (global) {
      for (u32 i = 0; i < globals.n; i++)
        if (globals[i].obj == id) { a = globals[i].alloc; return true; }
      if (cq) return outsideVar(id, true, a, true);
      return internal("unknown global");
    }
    for (u32 i = locals.n; i > frameBase; i--)
      if (locals[i - 1].obj == id) { a = locals[i - 1].alloc; return true; }
    // in the constant mode, a variable of the block whose expression is evaluated, outside the evaluation (S52)
    if (cq) return outsideVar(id, false, a, true);
    // only a reference whose declaration has not run yet: named in the initializer of the temporary it
    // binds, which runs first ([class.temporary]/6), before its own lifetime begins ([basic.life]/3, /5)
    return ub("[basic.life]/3, /5", "a reference used before its initialization is complete");
  }

  // Whether a typed expression is an lvalue.
  bool isLvalue(u32 e) const {
    const TExpr& x = prog.exprs[e];
    switch (x.kind) {
      case TK::Var: case TK::Deref: case TK::RefGlv: case TK::Assign: case TK::Compound: case TK::StrLit: case TK::Temp: case TK::ConstObj:
      case TK::Extend: case TK::Member: case TK::MemAccess: case TK::Activate: case TK::Base: case TK::Caught: case TK::TypeInfo:
        return true;
      case TK::Cond: return x.flag;
      case TK::Comma: return isLvalue(x.b);
      default: return false;
    }
  }

  struct Depth {
    Machine& m;
    bool ok;
    explicit Depth(Machine& mm) : m(mm), ok(++mm.depth <= mm.depthLimit && !(mm.cq && mm.stopped)) {
      if (!ok) m.stop("limit", "evaluation nested too deeply");
    }
    ~Depth() { m.depth--; }
  };

  bool evalInt(u32 e, const Val& old, const Val& rhs, u64& out) {
    Val v;
    if (!evalR(e, old, rhs, v)) return false;
    if (v.kind == VK::Unset) return unsetStop(v);   // S72 (asInt in Machine.lean)
    if (v.kind != VK::Int) return internal("integer expected");
    out = v.i;
    return true;
  }
  bool evalPtr(u32 e, const Val& old, const Val& rhs, Ptr& out) {
    Val v;
    if (!evalR(e, old, rhs, v)) return false;
    if (v.kind != VK::Ptr) return internal("pointer expected");
    out = v.p;
    return true;
  }
  static Val intVal(u64 i) {
    Val v;
    v.kind = VK::Int;
    v.i = i;
    return v;
  }
  static Val ptrVal(const Ptr& p) {
    Val v;
    v.kind = VK::Ptr;
    v.p = p;
    return v;
  }
  static Val memPtrVal(const Ptr& p) {
    Val v;
    v.kind = VK::MemPtr;
    v.p = p;
    return v;
  }
  // The member pointer value `p` holds, if it is not null, and the value holding one.
  static bool memPtrOf(const Ptr& p, memptr::MemPtrV& v) {
    if (p.kind == PK::Null) return false;
    v.cls = lookup::ClassId{p.alloc};
    for (u32 i = 0; i < p.pathN; i++) v.steps[i] = p.path[i];
    v.upN = p.idx;
    v.downN = p.bound;
    v.memberN = p.pathN - p.idx - p.bound;
    return true;
  }
  static Ptr ofMemPtr(const memptr::MemPtrV& v) {
    Ptr p;
    p.kind = PK::Whole;
    p.alloc = v.cls.v;
    for (u32 i = 0; i < v.n(); i++) p.path[i] = v.steps[i];
    p.pathN = v.n();
    p.idx = v.upN;
    p.bound = v.downN;
    return p;
  }
  bool evalMemPtr(u32 e, const Val& old, const Val& rhs, Ptr& out) {
    Val v;
    if (!evalR(e, old, rhs, v)) return false;
    if (v.kind != VK::MemPtr) return internal("pointer to member expected");
    out = v.p;
    return true;
  }

  bool evalL(u32 e, const Val& old, const Val& rhs, Loc& l) {
    Depth d(*this);
    if (!d.ok) return false;
    const TExpr& x = prog.exprs[e];
    switch (x.kind) {
      case TK::Var: {
        u32 a;
        if (!lookupVar(x.obj, x.flag, a)) return false;
        l.alloc = a;
        l.pathN = 0;
        return true;
      }
      // [expr.typeid]/1, /5 to /7: the object semantic analysis decided for the type
      case TK::TypeInfo: return typeInfoLoc(static_cast<TypeId>(x.value), l);
      case TK::StrLit: {
        l.pathN = 0;
        // [lex.string]/9: in the constant mode, each evaluation of the string-literal its own object (S53, constStr)
        if (cq) {
          l.alloc = constStr(e, false, x.value != 0 ? static_cast<u32>(x.value - 1) : NONE);
          return true;
        }
        // [lex.string]/9: a string literal object has static storage duration; whether
        // equal literals share an object is unspecified. Policy: they do.
        for (u32 i = 0; i < strings.n; i++) {
          const StrObj& o = strings[i];
          if (o.b != x.basic || o.n != x.argsN) continue;
          bool same = true;
          for (u32 k = 0; k < o.n && same; k++) same = prog.units[o.from + k] == prog.units[x.argsFrom + k];
          if (same) { l.alloc = o.alloc; return true; }
        }
        Alloc a{strType(x.basic, x.argsN), true, cells.n, x.argsN};
        a.isConst = true;   // [lex.string]/1: an array of const elements, a const object ([dcl.type.cv]/4)
        for (u32 k = 0; k < x.argsN; k++) {
          cells.push(Cell{true, intVal(convert(x.basic, prog.units[x.argsFrom + k]))});
          cellW.push(0);
          cellLoc.push(k);
        }
        allocs.push(a);
        strings.push(StrObj{x.basic, x.argsFrom, x.argsN, allocs.n - 1, e});
        l.alloc = allocs.n - 1;
        return true;
      }
      case TK::Deref: {
        Ptr p;
        return evalPtr(x.a, old, rhs, p) && derefPtr(p, l);
      }
      // the glvalue a reference designates (TExpr.refGlv, S54): no indirection, no check of the object's storage
      // ([dcl.ref]/6's note; refLoc in Machine.lean)
      case TK::RefGlv: {
        Ptr p;
        return evalPtr(x.a, old, rhs, p) && refLoc(p, l);
      }
      case TK::Temp:
        // [conv.rval]: the prvalue initializes the temporary, its result object
        l = Loc{alloc(static_cast<TypeId>(x.value), false), {}, 0};
        // one whose initialization an exception leaves is not constructed, and is not destroyed
        if (!initSub(l, x.a)) {
          if (unwinds(callDepth)) killAlloc(l.alloc);
          return false;
        }
        // [class.temporary]/11: temporaries are destroyed in the reverse order of their
        // initialization, so one is listed once its initialization is complete
        temps.push(l.alloc);
        if (cq) ctemps.push(l.alloc);
        return true;
      case TK::ConstObj:
        // [dcl.type.cv]/4: a temporary that is a const object, from the end of its initialization
        if (!evalL(x.a, old, rhs, l)) return false;
        setConst(l.alloc);
        return true;
      case TK::Extend:
        // [class.temporary]/6: the temporary a reference extends, created here as Temp (zero-initialized first with
        // static storage duration, as the variable of its own it was before S43), owned by the declaration of the
        // reference instead of the full-expression (`extended`)
        l = Loc{alloc(static_cast<TypeId>(x.value), x.flag), {}, 0};
        if (!initSub(l, x.a)) {
          if (unwinds(callDepth)) killAlloc(l.alloc);
          return false;
        }
        // [dcl.type.cv]/4: a const object from the end of its initialization
        markConst(x.obj, l.alloc);
        extended.push(l.alloc);
        if (cq) cextends.push(l.alloc);
        // S57 (State.staticTemps): its object, for [basic.start.term]/3
        if (x.flag) staticTemps.push(StaticTemp{x.obj, l.alloc});
        return true;
      case TK::Activate: {
        // [class.union.general]/5: after the value computation of the operands and before the
        // assignment, the union members the left operand nominates are created where they are
        // not active, the outermost first
        if (!evalL(x.a, old, rhs, l) || !live(l.alloc)) return false;
        for (u32 j = x.argsN; j > 0; j--) {
          u32 d = prog.args[x.argsFrom + j - 1];
          if (d >= l.pathN) continue;
          u32 i = l.pathN - 1 - d;
          if (unionAt(l, i)) setActive(l, i, l.path[i]);
        }
        return true;
      }
      case TK::Member: return evalL(x.a, old, rhs, l) && memberStep(l, x.cls, static_cast<u32>(x.value2));
      case TK::Base: {
        // [dcl.init.ref]/5: the base class subobject of the object, which need not be within its
        // lifetime ([basic.life]/8)
        if (!evalL(x.a, old, rhs, l) || !resolveAt(l, types.classT(x.cls))) return false;
        TypeId at = typeAt(allocs[l.alloc].ty, l.path, l.pathN);
        if (types[at].kind != TyKind::Class || types[at].cls != x.cls)
          return ub("[dcl.init.ref]/5, [defns.undefined]",
                    "the base class subobject of a glvalue that does not designate an object of the derived class");
        if (l.pathN >= kMaxPath) return internal("subobjects nested too deeply");
        Loc nl;
        if (!stepChecked(l, x.cls, static_cast<u32>(x.value2), nl)) return false;
        l = nl;
        return true;
      }
      case TK::MemAccess: {
        // [expr.mptr.oper]/4: E1 is sequenced before E2
        Ptr mp;
        if (!evalL(x.a, old, rhs, l) || !evalMemPtr(x.b, old, rhs, mp) || !resolveAt(l, types.classT(x.cls)) || !live(l.alloc)) return false;
        // /4: an object of another type; /6: the null member pointer value
        TypeId at = typeAt(allocs[l.alloc].ty, l.path, l.pathN);
        if (types[at].kind != TyKind::Class || types[at].cls != x.cls)
          return ub("[expr.mptr.oper]/4", "a pointer to member applied to an object of another type");
        if (mp.kind == PK::Null) return ub("[expr.mptr.oper]/6", "a pointer to member that is the null member pointer value");
        // the subobject the value selects (MemPtr.apply): for a member of an anonymous union member,
        // through that union, whose active member an access checks as for E1.E2
        memptr::MemPtrV v;
        memPtrOf(mp, v);
        if (v.upN != 0) {
          // /4: after a cast to a base class, the object is the base class subobject at `up` of an
          // object of the member's class
          if (!memptr::endsWith(l.path, l.pathN, v.up(), v.upN))
            return ub("[expr.mptr.oper]/4", "a pointer to member applied to an object whose most derived object does not contain the member");
          l.pathN -= v.upN;
          TypeId ot = typeAt(allocs[l.alloc].ty, l.path, l.pathN);
          if (types[ot].kind != TyKind::Class || types[ot].cls != v.cls)
            return ub("[expr.mptr.oper]/4", "a pointer to member applied to an object whose most derived object does not contain the member");
        }
        // [class.cdtor]/1, /3 (MODEL.md 14 [I]): the steps from the object the value applies to, through
        // the base class subobjects of `down` to the member, checked as `E1.B::m`'s (checkMemPtrPath in
        // Machine.lean); the subobject is MemPtr.apply's (apply_origin)
        lookup::ClassId c = v.upN != 0 ? v.cls : x.cls;
        for (u32 i = v.upN; i < v.n(); i++) {
          if (l.pathN >= kMaxPath) return internal("subobjects nested too deeply");
          Loc next;
          if (!stepChecked(l, c, v.steps[i], next)) return false;
          l = next;
          TypeId nt = typeAt(allocs[l.alloc].ty, l.path, l.pathN);
          if (types[nt].kind != TyKind::Class) {
            for (u32 j = i + 1; j < v.n(); j++) {
              if (l.pathN >= kMaxPath) return internal("subobjects nested too deeply");
              l.path[l.pathN++] = v.steps[j];
            }
            break;
          }
          c = types[nt].cls;
        }
        return true;
      }
      case TK::Assign: {
        // [expr.assign]/1: the right operand is sequenced before the left operand
        Val v;
        TypeId ty = static_cast<TypeId>(x.value);
        // S72: an indeterminate or erroneous value of an unsigned ordinary character type replaces the left operand's where
        // semantic analysis marked the right operand ([basic.indet]/2, TK::UCharValue)
        if (!evalR(x.b, old, rhs, v)) return false;
        return evalL(x.a, old, rhs, l) && writeAt(l, ty, v);
      }
      case TK::Compound: {
        Val rv, o, nv;
        TypeId ty = static_cast<TypeId>(x.value);
        return evalR(x.b, old, rhs, rv) && evalL(x.a, old, rhs, l) && readAt(l, ty, o) &&
               evalR(x.c, o, rv, nv) && writeAt(l, ty, nv);
      }
      case TK::Cond: {
        u64 c;
        return evalInt(x.a, old, rhs, c) && evalL(c != 0 ? x.b : x.c, old, rhs, l);
      }
      case TK::Comma:
        return evalDiscard(x.a, old, rhs) && evalL(x.b, old, rhs, l);
      // [except.handle]/15: the exception object, or its base class subobject the handler is of
      case TK::Caught: {
        if (!inCaught) return internal("the exception object outside the initialization of a handler's variable");
        if (caughtConv.kind == except::ConvKind::Base) {
          Ptr q;
          return upcastPtr(caughtConv.cls, caughtConv.base->path, caughtConv.base->pathN, addrOf(Loc{caughtAlloc, {}, 0}), true, q) &&
                 derefPtr(q, l);
        }
        l = Loc{caughtAlloc, {}, 0};
        return true;
      }
      // an operand of `?:` that is a throw-expression ([expr.cond]/2): it does not complete
      case TK::ThrowE: case TK::Rethrow: {
        Val v;
        if (!evalR(e, old, rhs, v)) return false;
        return internal("a throw-expression that completed");
      }
      default:
        return internal("not an lvalue");
    }
  }

  bool evalDiscard(u32 e, const Val& old, const Val& rhs) {
    Depth d(*this);
    if (!d.ok) return false;
    if (isLvalue(e)) {
      Loc l;
      return evalL(e, old, rhs, l);
    }
    Val v;
    return evalR(e, old, rhs, v);
  }

  bool evalR(u32 e, const Val& old, const Val& rhs, Val& out) {
    Depth d(*this);
    if (!d.ok) return false;
    const TExpr& x = prog.exprs[e];
    switch (x.kind) {
      case TK::IntLit: out = intVal(x.value); return true;
      case TK::NullPtr: out = ptrVal(Ptr()); return true;
      case TK::MemPtr: {
        Ptr p;
        if (x.flag) {
          if (x.argsN > kMaxPath) return internal("subobjects nested too deeply");
          p.kind = PK::Whole;
          p.alloc = x.cls.v;
          for (u32 i = 0; i < x.argsN; i++) p.path[i] = prog.paths[x.argsFrom + i];
          p.pathN = x.argsN;
        }
        out = memPtrVal(p);
        return true;
      }
      // [expr.eq]/5: the comparison semantic analysis chose (memPtrEq)
      case TK::MemPtrCmp: {
        Ptr p, q;
        if (!unsequenced(x.seq, [&] { return evalMemPtr(x.a, old, rhs, p); }, [&] { return evalMemPtr(x.b, old, rhs, q); }))
          return false;
        memptr::MemPtrV u, v;
        bool hu = memPtrOf(p, u), hv = memPtrOf(q, v);
        u32 r = memptr::eq(L, types, static_cast<u32>(x.value), hu ? &u : nullptr, hv ? &v : nullptr);
        if (r == 2)
          return stop("unspecified", "comparison of pointers to members of two classes neither of which is a base class of the other [expr.eq]/5");
        out = intVal((r == 1) != (static_cast<CmpOp>(x.op) == CmpOp::Ne));
        return true;
      }
      // [conv.mem]/2: to a pointer to member of a derived class; [expr.static.cast]/11: to a pointer to
      // member of a base class; the null member pointer value stays null
      case TK::MemPtrConv: case TK::MemPtrCast: {
        Ptr p;
        if (!evalMemPtr(x.a, old, rhs, p)) return false;
        memptr::MemPtrV v;
        if (!memPtrOf(p, v)) {
          out = memPtrVal(p);
          return true;
        }
        const u32* path = prog.args.p + x.argsFrom;
        memptr::Conv c = x.kind == TK::MemPtrConv ? memptr::toDerived(L, types, x.cls, path, x.argsN, v)
                                                  : memptr::toBase(path, x.argsN, v);
        if (c == memptr::Conv::TooDeep) return internal("subobjects nested too deeply");
        if (c == memptr::Conv::Undefined) {
          if (x.kind == TK::MemPtrConv)
            return ub("[conv.mem]/2", "a pointer to member converted to a class that neither contains its member nor is a base class of the class containing it, per subobject");
          return ub("[expr.static.cast]/11", "a pointer to member cast to a base class that neither contains its member nor is a base class of the class containing it, per subobject");
        }
        out = memPtrVal(ofMemPtr(v));
        return true;
      }
      case TK::Old: out = old; return true;
      case TK::Rhs: out = rhs; return true;
      case TK::Load: {
        Loc l;
        return evalL(x.a, old, rhs, l) && readAt(l, static_cast<TypeId>(x.value), out);
      }
      // S72: an evaluation where [basic.indet]/2 lets an indeterminate or erroneous value of an unsigned ordinary character type
      // be produced: a read (readCarry), a call (invoke, its value not checked as an unmarked call's is), the handler's
      // initialization from the exception object
      case TK::UCharValue: {
        const TExpr& y = prog.exprs[x.a];
        if (y.kind == TK::Load) {
          Loc l;
          return evalL(y.a, old, rhs, l) && readCarry(l, static_cast<TypeId>(y.value), out);
        }
        if (y.kind == TK::Call || y.kind == TK::MCall || y.kind == TK::CallPtr) return invoke(x.a, nullptr, out);
        if (y.kind == TK::CaughtValue) return caughtValue(static_cast<TypeId>(y.value), out, true);
        return evalR(x.a, old, rhs, out);
      }
      case TK::Build: return noResult();
      case TK::Zero: {
        TypeId ty = static_cast<TypeId>(x.value);
        out = isArrayOrClass(ty) ? zeroObj(ty) : zeroOf(ty);
        return true;
      }
      case TK::InThis: return internal("a default member initializer outside an initialization");
      case TK::FromVoid: {
        Ptr p, q;
        if (!evalPtr(x.a, old, rhs, p) || !fromVoid(static_cast<TypeId>(x.value), p, q)) return false;
        out = ptrVal(q);
        return true;
      }
      case TK::Upcast: {
        // [conv.ptr]/3: the null pointer value stays null; a pointer to an object of the class
        // points to its base class subobject
        Ptr p, r;
        // S68: the object of the derived class at the start of storage an allocation function call returned
        if (!evalPtr(x.a, old, rhs, p) || !startPtrAs(p, types.classT(x.cls), NONE) ||
            !upcastPtr(x.cls, prog.args.p + x.argsFrom, x.argsN, p, true, r)) return false;
        out = ptrVal(r);
        return true;
      }
      case TK::DynCast: {
        Ptr p, r;
        if (!evalPtr(x.a, old, rhs, p) || !dynCastPtr(x.cls, x.vcls, p, r)) return false;
        out = ptrVal(r);
        return true;
      }
      // S75: the operand of a dynamic_cast whose result is the operand, checked (dynOperand)
      case TK::DynCheck: {
        Ptr p;
        if (!evalPtr(x.a, old, rhs, p) || !dynOperand(x.cls, p, x.flag)) return false;
        out = ptrVal(p);
        return true;
      }
      case TK::DynCastRef: {
        // [expr.dynamic.cast]/7 to /10 for a glvalue operand, at its address (dynCastRef in Machine.lean):
        // DynCast's run-time check; its failure, the null pointer value, throws the exception semantic
        // analysis decided (Program::badCast); the address of a glvalue is never null ([expr.unary.op]/1)
        Ptr p, r;
        if (!evalPtr(x.a, old, rhs, p)) return false;
        if (p.kind == PK::Null)
          return ub("[expr.unary.op]/1, [expr.dynamic.cast]/7", "the operand of a dynamic_cast does not refer to an object");
        if (!dynCastPtr(x.cls, x.vcls, p, r, true)) return false;
        if (r.kind != PK::Null) {
          out = ptrVal(r);
          return true;
        }
        // S56: in the constant mode, [expr.const.core]/2: "a construction of an exception object" (BadCast), or where no
        // definition of std::bad_cast is reachable, the bullet on a dynamic_cast that would throw (BadCastUnreachable)
        if (cq) return notConst(cq->badCastDefined() ? NotConst::BadCast : NotConst::BadCastUnreachable);
        if (prog.badCast == NONE) return internal("a failed dynamic_cast to a reference type without the exception it throws");
        Val v;
        if (!evalR(prog.badCast, old, rhs, v)) return false;
        return internal("a throw-expression that completed");
      }
      // [expr.static.cast]/2: a static_cast to a reference to a derived class, on the operand's address, evaluated as
      // the pointer's downcast (S44: a node of its own for [class.temporary]/6)
      case TK::DowncastRef:
      case TK::Downcast: {
        // [expr.static.cast]/10: to the object of the derived class whose base class subobject the
        // pointer points to; the null pointer value stays null; otherwise undefined
        Ptr p;
        if (!evalPtr(x.a, old, rhs, p)) return false;
        // S68: the object of the base class at the start of storage an allocation function call returned
        if (!startPtrAs(p, typeAt(types.classT(x.cls), prog.args.p + x.argsFrom, x.argsN), types.classT(x.cls))) return false;
        if (p.kind == PK::Null) {
          out = ptrVal(p);
          return true;
        }
        // S56: the unspecified object a reference not usable is treated as binding to, of a constexpr-unknown dynamic type
        if (isUnspec(p.alloc))
          return notConst(NotConst::NotYet, "a static_cast to a derived class of the unspecified object a reference not usable in constant expressions is treated as binding to");
        auto bad = [&] {
          return ub("[expr.static.cast]/10",
                    "a pointer to a base class that does not point to a base class subobject of an object of the derived class");
        };
        Loc l;
        if (!objectPath(p, l) || l.pathN < x.argsN) return bad();
        u32 pre = l.pathN - x.argsN;
        TypeId root = allocs[l.alloc].ty;
        // the pointer points to the base class subobject at the recorded path of the object
        for (u32 i = 0; i < x.argsN; i++)
          if (l.path[pre + i] != prog.args[x.argsFrom + i]) return bad();
        TypeId at = typeAt(root, l.path, pre);
        if (types[at].kind != TyKind::Class || types[at].cls != x.cls) return bad();
        l.pathN = pre;
        out = ptrVal(addrOf(l));
        return true;
      }
      case TK::Decay: {
        Loc l;
        if (!evalL(x.a, old, rhs, l)) return false;
        // S73: [conv.array]/1 against the operand's array type (decayAt)
        Ptr p;
        if (!decayAt(l, static_cast<TypeId>(x.value), p)) return false;
        out = ptrVal(p);
        return true;
      }
      case TK::IntConv: {
        u64 v;
        if (!evalInt(x.a, old, rhs, v)) return false;
        out = intVal(convert(x.basic, v));
        return true;
      }
      case TK::PtrToBool: {
        Val v;
        if (!evalR(x.a, old, rhs, v)) return false;
        // S92, [conv.bool]: a pointer to function is never null
        if (v.kind == VK::Fn) { out = intVal(1); return true; }
        if (v.kind != VK::Ptr) return internal("pointer expected");
        out = intVal(v.p.kind != PK::Null);
        return true;
      }
      case TK::Neg: {
        u64 v;
        if (!evalInt(x.a, old, rhs, v)) return false;
        u64 r;
        Undefined u;
        if (!lift(negInt(t, x.basic, v, r, u), u)) return false;
        out = intVal(r);
        return true;
      }
      case TK::BitNot: {
        u64 v;
        if (!evalInt(x.a, old, rhs, v)) return false;
        out = intVal(convert(x.basic, ~v));
        return true;
      }
      case TK::LogNot: {
        u64 v;
        if (!evalInt(x.a, old, rhs, v)) return false;
        out = intVal(v == 0);
        return true;
      }
      case TK::Arith: {
        u64 a, b, r;
        Undefined u;
        if (!unsequenced(x.seq, [&] { return evalInt(x.a, old, rhs, a); }, [&] { return evalInt(x.b, old, rhs, b); }) ||
            !lift(arithInt(t, static_cast<IntOp>(x.op), x.basic, a, b, r, u), u))
          return false;
        out = intVal(r);
        return true;
      }
      case TK::Shift: {
        // [expr.shift]/4: E1 is sequenced before E2
        u64 a, b;
        if (!evalInt(x.a, old, rhs, a) || !evalInt(x.b, old, rhs, b)) return false;
        u64 r;
        Undefined u;
        if (!lift(shiftInt(t, x.flag, x.basic, x.basic2, a, b, r, u), u)) return false;
        out = intVal(r);
        return true;
      }
      case TK::Cmp: {
        u64 a, b;
        if (!unsequenced(x.seq, [&] { return evalInt(x.a, old, rhs, a); }, [&] { return evalInt(x.b, old, rhs, b); }))
          return false;
        out = intVal(cmpInt(t, static_cast<CmpOp>(x.op), x.basic, a, b));
        return true;
      }
      case TK::PtrAdd:
      case TK::Index: {
        Ptr p, q;
        u64 i;
        if (x.kind == TK::PtrAdd) {
          if (!unsequenced(x.seq, [&] { return evalPtr(x.a, old, rhs, p); }, [&] { return evalInt(x.b, old, rhs, i); }))
            return false;
        } else if (x.flag) {
          // [expr.sub]/1: the first expression as written is sequenced before the second
          if (!evalInt(x.b, old, rhs, i) || !evalPtr(x.a, old, rhs, p)) return false;
        } else {
          if (!evalPtr(x.a, old, rhs, p) || !evalInt(x.b, old, rhs, i)) return false;
        }
        // the offset as a mathematical integer; an unsigned value above the signed range
        // cannot be inside any array
        bool sg = isSignedBasic(t, x.basic2);
        bool huge = !sg && (i >> 63);
        long long k = static_cast<long long>(i);
        if (x.kind == TK::PtrAdd && x.flag) {
          if (!huge && k == static_cast<long long>(0x8000000000000000ull)) huge = true;
          else k = -k;
        }
        // S68: the element type, which semantic analysis records in `value` for the operators of the program
        TypeId ety = (x.value >> 63) ? static_cast<TypeId>(x.value & 0xffffffffu) : NONE;
        if (!ptrAdd(p, k, huge, ety, q)) return false;
        out = ptrVal(q);
        return true;
      }
      case TK::PtrDiff: {
        Ptr p, q;
        long long r;
        if (!unsequenced(x.seq, [&] { return evalPtr(x.a, old, rhs, p); }, [&] { return evalPtr(x.b, old, rhs, q); }) ||
            !ptrDiff(p, q, r))
          return false;
        out = intVal(static_cast<u64>(r));
        return true;
      }
      case TK::PtrCmp: {
        Val a, b;
        bool r;
        if (!unsequenced(x.seq, [&] { return evalR(x.a, old, rhs, a); }, [&] { return evalR(x.b, old, rhs, b); })) return false;
        // S92, [expr.eq]/4: pointers to functions equal iff both null or to one function; [expr.rel]/5: unequal ones unordered
        if (a.kind == VK::Fn || b.kind == VK::Fn) {
          bool eq = a.kind == VK::Fn && b.kind == VK::Fn && a.fn == b.fn;
          CmpOp op = static_cast<CmpOp>(x.op);
          if (op == CmpOp::Eq || op == CmpOp::Ne) out = intVal(eq == (op == CmpOp::Eq));
          else if (eq) out = intVal(op == CmpOp::Le || op == CmpOp::Ge);
          else return stop("unspecified", "relational comparison of unequal pointers to functions [expr.rel]/5");
          return true;
        }
        if (a.kind != VK::Ptr || b.kind != VK::Ptr) return internal("pointer expected");
        if (!ptrCmp(static_cast<CmpOp>(x.op), a.p, b.p, r)) return false;
        out = intVal(r);
        return true;
      }
      // S92: the pointer to a function (TExpr.fnAddr)
      case TK::FnAddr: {
        out = Val{};
        out.kind = VK::Fn;
        out.fn = x.fn;
        return true;
      }
      case TK::CallPtr: {
        if (types[types[TypeId(x.value)].inner].kind == TyKind::Class) return noResult();
        if (!invoke(e, nullptr, out)) return false;
        if (out.kind == VK::Unset) return unsetStop(out);
        return true;
      }
      case TK::LogAnd: {
        u64 a;
        if (!evalInt(x.a, old, rhs, a)) return false;
        if (a == 0) { out = intVal(0); return true; }
        return evalR(x.b, old, rhs, out);
      }
      case TK::LogOr: {
        u64 a;
        if (!evalInt(x.a, old, rhs, a)) return false;
        if (a != 0) { out = intVal(1); return true; }
        return evalR(x.b, old, rhs, out);
      }
      case TK::Cond: {
        if (x.flag) return internal("lvalue conditional as a prvalue");
        u64 c;
        return evalInt(x.a, old, rhs, c) && evalR(c != 0 ? x.b : x.c, old, rhs, out);
      }
      case TK::PostIncr: {
        Loc l;
        Val o, nv;
        TypeId ty = static_cast<TypeId>(x.value);
        if (!evalL(x.a, old, rhs, l) || !readAt(l, ty, o) || !evalR(x.c, o, intVal(1), nv) || !writeAt(l, ty, nv))
          return false;
        out = o;
        return true;
      }
      case TK::Addr: {
        Loc l;
        if (!evalL(x.a, old, rhs, l)) return false;
        out = ptrVal(addrOf(l));
        return true;
      }
      case TK::Comma:
        return evalDiscard(x.a, old, rhs) && evalR(x.b, old, rhs, out);
      case TK::FloatLit: out = intVal(x.value); return true;
      case TK::FloatConv: {
        u64 v, r;
        Undefined u;
        if (!evalInt(x.a, old, rhs, v) || !lift(convFloat(t, x.basic, x.basic2, v, r, u), u)) return false;
        out = intVal(r);
        return true;
      }
      case TK::FNeg: {
        u64 v;
        if (!evalInt(x.a, old, rhs, v)) return false;
        u64 r = negFloat(formatOf(t, x.basic), v);
        // [expr.const.core]/2's arithmetic bullet, in the constant mode (S52), as constEval checks it
        if (cq && !floatConstantOk(formatOf(t, x.basic), &v, 1, r)) return notConst(NotConst::Undefined);
        out = intVal(r);
        return true;
      }
      case TK::FArith: {
        u64 a, b, r;
        Undefined u;
        if (!unsequenced(x.seq, [&] { return evalInt(x.a, old, rhs, a); }, [&] { return evalInt(x.b, old, rhs, b); }) ||
            !lift(arithFloat(formatOf(t, x.basic), static_cast<FloatOp>(x.op), a, b, r, u), u))
          return false;
        // [expr.const.core]/2: "an arithmetic expression where all operands are finite and the result is not finite, any
        // operand is a signaling NaN, or no operand is NaN and the result is NaN", in the constant mode (S52)
        if (cq) {
          u64 ops[2] = {a, b};
          if (!floatConstantOk(formatOf(t, x.basic), ops, 2, r)) return notConst(NotConst::Undefined);
        }
        out = intVal(r);
        return true;
      }
      case TK::FCmp: {
        u64 a, b;
        if (!unsequenced(x.seq, [&] { return evalInt(x.a, old, rhs, a); }, [&] { return evalInt(x.b, old, rhs, b); }))
          return false;
        out = intVal(cmpFloat(formatOf(t, x.basic), static_cast<CmpOp>(x.op), a, b));
        return true;
      }
      case TK::EnumConv: {
        u64 v, r;
        if (!evalInt(x.a, old, rhs, v)) return false;
        if (!enumConvert(t, x, v, r))
          return ub("[expr.static.cast]/8", "value outside the range of the enumeration");
        out = intVal(r);
        return true;
      }
      case TK::Call: case TK::MCall: {
        const TFun* f = callee(x);
        if (f && types[f->ret].kind == TyKind::Class) return noResult();
        if (!invoke(e, nullptr, out)) return false;
        // S72: a call semantic analysis did not mark (TK::UCharValue) whose value is indeterminate or erroneous, of an
        // unsigned ordinary character type its return statement carried ([basic.indet]/2; MODEL.md 9.1's S72 [I])
        if (out.kind == VK::Unset) return unsetStop(out);
        return true;
      }
      // [over.match.oper]/2: an operator function called in operator notation, its operands unsequenced as
      // the built-in operator's: the object expression first if it is the operand evaluated first
      case TK::OpCall: {
        if (prog.exprs[x.a].kind != TK::MCall) return internal("an operator call that is not a member function call");
        return invoke(x.a, nullptr, out, true, ((x.seq == Seq::Reversed) != x.flag) ? 1 : 0);
      }
      // S61: an explicit destructor call ([class.dtor]/16, [expr.call]/4; Machine.lean's `.dtorCall`)
      case TK::DtorCall: {
        // the object the object expression refers to, then its conversions to the destructor's class, as for an MCall
        Vec<u32> peeled;
        u32 oe = x.a;
        while (peeled.n < 1000 && prog.exprs[oe].kind == TK::Member) {
          const ClassLayout* pc = L.cls(prog.exprs[oe].cls);
          if (!pc || prog.exprs[oe].value2 >= pc->nbases) break;
          peeled.push(oe);
          oe = prog.exprs[oe].a;
        }
        Loc l, ol;
        // S68: the object at the start of storage an allocation function call returned, by the object expression's class
        bool ok = evalL(oe, old, rhs, l) &&
                  resolveAt(l, types.classT(peeled.n > 0 ? prog.exprs[peeled[peeled.n - 1]].cls : x.cls));
        ol = l;
        for (u32 i = peeled.n; ok && i > 0; i--)
          ok = memberStep(l, prog.exprs[peeled[i - 1]].cls, static_cast<u32>(prog.exprs[peeled[i - 1]].value2));
        free(peeled.p);
        if (!ok || !live(l.alloc)) return false;
        // [class.dtor]/16: an object not of the destructor's class or a class derived from it
        TypeId at = typeAt(allocs[l.alloc].ty, l.path, l.pathN);
        if (types[at].kind != TyKind::Class || !(types[at].cls == x.cls))
          return ub("[class.dtor]/16", "a destructor invoked for an object that is not of its class or of a class derived from it");
        // in the constant mode, [expr.const.core]/2: for an object whose lifetime did not begin within the evaluation
        if (outsideOf(l.alloc) || isUnspec(l.alloc)) return notConst(NotConst::Destruction);
        // S71: [basic.life]/7 for an object whose lifetime implicit object creation did not begin (Alloc::unbegun)
        if (listHas(allocs[l.alloc].unbegun, l.path, l.pathN, true))
          return ub("[basic.life]/7", "a destructor invoked for an object whose lifetime has not begun: a subobject, not of an implicit-lifetime type, of an object implicit object creation created ([intro.object]/13's note), or an object within one");
        // [class.dtor]/18: invoked for an object whose lifetime has ended
        CState st;
        if (endedAlong(l) || (stateOf(l, st) && (st == CState::StartedDestructing || st == CState::DestructingBases || st == CState::Destructed)))
          return ub("[class.dtor]/18", "a destructor invoked for an object whose lifetime has ended");
        if (!checkBaseInit(ol) || !checkLifetimeCall(l)) return false;
        // the object destroyed: for a virtual call the final overrider's ([expr.call]/2, [class.cdtor]/4)
        Loc tl = l;
        if (x.vcall != 0) {
          lookup::ClassId dc{};
          DynPhase ph = DynPhase::Started;
          Ptr dq;
          Loc dobj = l;
          if (!readDyn(l, dc, ph, dq, &dobj)) return ub("[basic.life]/7", "a member function called for an object outside its lifetime");
          if (ph == DynPhase::Started)
            return ub("[class.base.init]/18", "a member function called before the mem-initializers for base classes have completed");
          lookup::FunId fid = x.fn;
          const FinalOverrider* entry = nullptr;
          bool conv = true;
          if (!virtualFinal(x, l, dc, ph, dq, dobj, fid, tl, entry, conv) || !checkSibling(ol)) return false;
        }
        TypeId tt = typeAt(allocs[tl.alloc].ty, tl.path, tl.pathN);
        if (types[tt].kind != TyKind::Class) return internal("the final overrider of a destructor for an object that is not of a class type");
        // [class.dtor]/13: the virtual base class subobjects destroyed only if the object is not a base class subobject
        bool mostDerived = tl.pathN == 0 || !baseStep(tl, tl.pathN - 1);
        if (!destroyClass(tl, types[tt].cls, mostDerived)) return false;
        endLifetime(tl);
        out = Val();
        return true;
      }
      // S62: a placement new-expression whose allocation function is operator new(std::size_t, void*) ([expr.new]/19;
      // Machine.lean's `.placementNew`): the placement argument, then the allocation function's invocation, performed by
      // the machine itself ([new.delete.placement]/1 to /3), then the reuse of the storage and the initialization (/25)
      case TK::PlacementNew: {
        Ptr pv;
        if (!evalPtr(x.a, old, rhs, pv)) return false;
        // [expr.new]/22
        if (pv.kind == PK::Null)
          return ub("[expr.new]/22", "the non-allocating form operator new(std::size_t, void*) returns the null pointer value it is given");
        TypeId ty = static_cast<TypeId>(x.value);
        Loc l;
        // S68: the start of storage reused for an object of another type; an implicitly created array's first element
        pv = implicitPlaceArg(commitView(canonStart(pv)), ty);   // S70: commitView
        // S67: the first object in storage an allocation function call returned that holds none (placeFirst); S68: or anew,
        // the object there of another type having ended its lifetime (reuseAnew)
        bool first = false;
        if (!placeFirst(pv, ty, l, first)) return false;
        if (!first && !reuseAnew(pv, ty, l, first)) return false;
        // S69: an object of another type or at an offset in an object's storage (placeRegion); otherwise S62's target, the
        // objects of the other allocations of its storage root whose storage it reuses ending (endOthers)
        if (!first) {
          if (regionWanted(pv, ty, false)) {
            if (!placeRegion(pv, ty, false, l)) return false;
          } else if (!placeTarget(pv, ty, l) || !endOthers(l, ty))
            return false;
        }
        if (x.flag && l.pathN != 0)
          return stop("not in the reference yet", "a placement new-expression creating a const object in the storage of a subobject is not in the reference yet");
        // [basic.life]/2: the storage is reused before the new-initializer is evaluated
        reuseAt(l, ty);
        u32 rn = reads.n, wn = writes.n;
        u32 i0 = cellIndex(allocs[l.alloc].ty, l.path, l.pathN);
        u32 cn = L.cellCount(types, ty);
        bool good = initKnown([&] {
          // zero-initialization first keeps the cells' marks of indeterminate values until the initialization writes them
          if (x.value2 & 1) {
            Vec<Cell> zc;
            zeroCells(ty, zc);
            for (u32 k = 0; k < zc.n && k < cn; k++) {
              Cell c = zc[k];
              c.indet = true;
              cells[allocs[l.alloc].cellFrom + i0 + k] = c;
            }
            free(zc.p);
          }
          for (u32 i = 0; i < x.argsN;) {
            u32 len = itemLen(x.argsFrom, x.argsN, i);
            if (!initItems(l, x.argsFrom + i, len, false, false)) return false;
            reads.n = rn;
            writes.n = wn;
            i += len;
          }
          return true;
        });
        if (!good) {
          // /27: the deallocation function called (no action), the storage without an object; S67: storage an allocation
          // function call returned that held none before holds none again
          if (unwinds(callDepth)) {
            if (first) emptyAgain(l.alloc);
            else vacate(l);
          }
          return false;
        }
        if (x.value2 & 1)
          for (u32 k = 0; k < cn; k++) cells[allocs[l.alloc].cellFrom + i0 + k].indet = false;
        reads.n = rn;
        writes.n = wn;
        for (u32 k = 0; k < cn; k++) writes.push(key(l.alloc, i0 + k));
        // [expr.new]/1's note: a const complete object, from the end of its initialization ([dcl.type.cv]/4)
        if (x.flag && l.pathN == 0) {
          allocs[l.alloc].isConst = true;
          allocs[l.alloc].constNew = true;
        }
        out = ptrVal(addrOf(l));
        return true;
      }
      // S63: a non-placement new-expression whose allocation function is operator new(std::size_t) (Machine.lean's
      // `.newObj`): the allocation function's invocation, performed by the machine, then the initialization (/25)
      // S67: a call of a replaceable global allocation or deallocation function by its operator-function-id (Machine.lean's
      // `.allocCall`), performed by the machine
      case TK::AllocCall: {
        bool isNew = (x.value & 1) != 0, isArr = (x.value & 2) != 0;
        u32 m = x.argsN;
        // S70: the non-allocating forms (size, then void*), constexpr ([new.syn])
        bool nonAlloc = isNew && m == 2 && x.value2 == (static_cast<u64>(AllocParam::Ptr) << 2);
        // [expr.const.core]/2: an invocation of a non-constexpr function
        if (cq && !nonAlloc) return notConst(NotConst::Call);
        // [intro.execution]/16: in the constant mode an unset order is read as written (inOrder in Machine.lean, S52)
        if (m >= 2 && x.seq == Seq::Unset && !cq) return undecided();
        bool rev = m >= 2 && x.seq == Seq::Reversed;
        bool hasSize = false, hasAlign = false, nothrow = false;
        u64 size = 0, align = 0;
        Ptr pv;
        for (u32 j = 0; j < m; j++) {
          u32 i = rev ? m - 1 - j : j;
          AllocParam k = static_cast<AllocParam>((x.value2 >> (2 * i)) & 3);
          u32 ae = prog.args[x.argsFrom + i];
          if (k == AllocParam::Size) {
            if (!evalInt(ae, Val(), Val(), size)) return false;
            hasSize = true;
          } else if (k == AllocParam::Align) {
            if (!evalInt(ae, Val(), Val(), align)) return false;
            hasAlign = true;
          } else if (k == AllocParam::Ptr) {
            if (!evalPtr(ae, Val(), Val(), pv)) return false;
          } else {
            Val v;
            if (!evalR(ae, Val(), Val(), v)) return false;
            nothrow = true;
          }
        }
        if (nonAlloc) {
          Ptr q;
          if (!nonAllocCall(size, pv, isArr, q)) return false;
          out = ptrVal(q);
          return true;
        }
        if (isNew) {
          // [new.delete.general]/1
          if (hasAlign && !validAlignment(align))
            return ub("[new.delete.general]/1", "an alignment argument of an allocation function that is not a valid alignment value ([basic.align]/4: a non-negative integral power of two)");
          if (size > 9223372036854775807ull) {
            char msg[300];
            snprintf(msg, sizeof msg, "a call of %s requesting %llu bytes, beyond the implementation-defined maximum size of an object (DESIGN.md component 1: allocation never fails within the machine's capacity)",
                     isArr ? "operator new[]" : "operator new", static_cast<unsigned long long>(size));
            return stop("limit", msg);
          }
          // storage of a new allocation holding no object (Machine.lean's comment)
          Alloc a{types.basic(Basic::Void), true, cells.n, 0};
          a.call = true;
          a.callArr = isArr;
          a.callN = size;
          a.noObj = true;
          a.aligned = hasAlign;
          a.align = align;
          a.pad = repr::Pad::Indet;   // S81: dynamic storage duration ([basic.indet]/1)
          allocs.push(a);
          Ptr p;
          p.kind = PK::Whole;
          p.alloc = allocs.n - 1;
          p.pathN = 0;
          p.past = false;
          out = ptrVal(p);
          return true;
        }
        if (!deallocCall(isArr, pv, hasSize, size, hasAlign, align, nothrow)) return false;
        out = Val();
        return true;
      }
      case TK::NewObj: {
        TypeId ty = static_cast<TypeId>(x.value);
        bool zero = (x.value2 & 1) != 0;
        // S65: the arguments of a replaceable form with a new-placement, in the order recorded ([expr.call]/8): the
        // alignment value (`c`), valid or undefined ([new.delete.general]/1), and the argument of `const std::nothrow_t&`
        u64 alignV = 0;
        if (!newArgs(x, NONE, nullptr, alignV)) return false;
        u32 a = allocRaw(ty, zero);
        allocs[a].dynamic = true;
        allocs[a].aligned = x.c != NONE;
        allocs[a].align = alignV;
        // S81: its padding bits indeterminate ([basic.indet]/1); the machine's zero-initialization before an aggregate
        // initialization changes no padding state (S87: before, trickPad's union case)
        allocs[a].pad = repr::Pad::Indet;
        u32 cn = allocs[a].cellN;
        // [basic.indet]/1: the bytes of storage newly obtained for an object with dynamic storage duration are indeterminate
        if (!zero)
          for (u32 k = 0; k < cn; k++) cells[allocs[a].cellFrom + k].indet = true;
        Loc l{a, {}, 0};
        u32 rn = reads.n, wn = writes.n;
        bool good = initKnown([&] {
          for (u32 i = 0; i < x.argsN;) {
            u32 len = itemLen(x.argsFrom, x.argsN, i);
            if (!initItems(l, x.argsFrom + i, len, false, false)) return false;
            reads.n = rn;
            writes.n = wn;
            i += len;
          }
          return true;
        });
        if (!good) {
          // /27: the deallocation function called, the storage deallocated, then the exception goes on; S65: for operator
          // new(std::size_t, std::align_val_t) [expr.delete]/9's, without an alignment parameter, whose precondition fails
          if (unwinds(callDepth)) {
            // S78: [expr.delete]/9's for new-extended alignment has one, passed the type's alignment (deallocAlignWhy)
            char m[400];
            if (x.a == NONE)
              if (const char* w = deallocAlignWhy(m, kExcPathMissing, "the deallocation function of the new-expression's exception path",
                                                  (x.value2 >> 1) & 0x7fffffffu, allocs[a]))
                return ub("[new.delete.single]/11, [structure.specifications]/3.4", w);
            killAlloc(a);
          }
          return false;
        }
        reads.n = rn;
        writes.n = wn;
        for (u32 k = 0; k < cn; k++) writes.push(key(a, k));
        // [expr.new]/1's note: a const object, from the end of its initialization ([dcl.type.cv]/4)
        if (x.flag) allocs[a].isConst = true;
        out = ptrVal(addrOf(l));
        return true;
      }
      // S64: an array new-expression (Machine.lean's `.newArray`); S65: with a replaceable form's new-placement; S66: or with
      // the non-allocating form operator new[](std::size_t, void*)
      case TK::NewArray: {
        const NewArr na = prog.newArrs[static_cast<u32>(x.value)];
        u64 n = na.n;
        // S65: the bound and the arguments of a replaceable form with a new-placement, in the order recorded ([expr.call]/8);
        // S66: the placement argument among them
        u64 bv = 0, alignV = 0;
        Ptr pv;
        if (!newArgs(x, x.b, &bv, alignV, false, na.place, &pv)) return false;
        if (x.b != NONE) {
          // /8: the bound's value, evaluated first; invalid: less than zero, over the maximum size of an allocated object,
          // fewer elements than the new-initializer provides for
          u64 v = bv;
          bool neg = na.boundSigned && (v >> 63) != 0, big = false;
          // S65: a floating-point value judged before its conversion to std::size_t (FloatArith.boundValue); a NaN's
          // conversion is undefined ([conv.fpint]/1)
          if (na.boundFloat) {
            u64 mag;
            if (!boundValueFloat(formatOf(t, na.floatType), bv, neg, big, mag))
              return ub("[conv.fpint]/1", "the conversion of an array new-expression's bound of a floating-point type whose value is a NaN to std::size_t");
            v = mag;
          }
          unsigned __int128 size = static_cast<unsigned __int128>(v) * sizeOf(na.elem);
          if (neg || big || size > static_cast<unsigned __int128>(9223372036854775807ull) || na.k > v) {
            // S65: /8.2.1: a nothrow form's value is the null pointer value, no allocation function called, no exception;
            // S66: the non-allocating form's too, whose exception specification is non-throwing
            if (x.a != NONE || na.place != NONE) {
              out = ptrVal(Ptr());
              return true;
            }
            if (cq) {
              if (!cq->badArrayNewLengthDefined()) return notConst(NotConst::BadArrayNewLengthUnreachable);
              for (u32 i = 0; i < guards.n; i++)
                if (guards[i].kind == GK::Try)
                  return notConst(NotConst::NotYet, "an array new-expression whose bound is invalid within a try block of the evaluation (slice 4 of the constant evaluation of calls, CLAUDE.md \"Next\")");
              return notConst(NotConst::BadArrayNewLength);
            }
            if (prog.badArrayNewLength == NONE)
              return stop("not in the reference yet", "the std::bad_array_new_length an array new-expression throws for an invalid bound without the implementation's <new> is not in the reference yet");
            Val tv;
            if (!evalR(prog.badArrayNewLength, old, rhs, tv)) return false;
            return internal("a throw-expression that completed");
          }
          n = v;
        }
        // S65: the alignment value, at the call of the allocation function: valid, or undefined ([new.delete.general]/1)
        if (x.c != NONE && !validAlignment(alignV))
          return ub("[new.delete.general]/1", "an alignment argument of an allocation function that is not a valid alignment value ([basic.align]/4: a non-negative integral power of two)");
        u64 per = L.cellCount(types, na.elem);
        bool placed = na.place != NONE;
        bool first = false;
        u32 a;
        Loc l;
        TypeId ty;
        if (placed) {
          // S66: the non-allocating form ([new.delete.placement]/5, /6), performed by the machine: no allocation, no array
          // allocation overhead (/21's example), the array object created in place of the array object whose first element
          // the placement argument points to (placeArrayTarget); [expr.new]/22: a null result undefined
          if (pv.kind == PK::Null)
            return ub("[expr.new]/22", "the non-allocating form operator new[](std::size_t, void*) returns the null pointer value it is given");
          pv = commitView(canonStart(pv));   // S68: the start of storage reused for an object of another type; S70: commitView
          // an array of no elements occupies no storage, reuses none and ends no lifetime: the value is the placement
          // argument (MODEL.md 9.1's S66 [I]); in the constant mode no object is transparently replaceable by it
          if (n == 0) {
            if (cq) return notConst(NotConst::PlacementNew);
            if (pv.alloc >= allocs.n) return internal("bad allocation");
            if (!allocs[pv.alloc].live)
              return stop("not in the reference yet", "an array placement new-expression of no elements whose placement argument points to storage whose duration has ended is not in the reference yet");
            TypeId pt = typeAt(allocs[pv.alloc].ty, pv.path, pv.pathN);
            if (pv.kind == PK::Elem && types[pt].kind == TyKind::Array) pt = types[pt].inner;
            if (!sameUnqualElem(pt, na.elem))
              return stop("not in the reference yet", "an array placement new-expression of no elements whose placement argument does not point to an object of its element type or into an array of them is not in the reference yet");
            out = ptrVal(pv);
            return true;
          }
          ty = types.array(na.cq, na.elem, static_cast<u32>(n));
          // S67: the first object in storage an allocation function call returned that holds none (placeFirst)
          if (!placeFirst(pv, ty, l, first)) return false;
          // S69: as the single-object form's
          if (!first) {
            if (regionWanted(pv, ty, true)) {
              if (!placeRegion(pv, ty, true, l)) return false;
            } else if (!placeArrayTarget(pv, ty, l) || !endOthers(l, ty))
              return false;
          }
          if (na.cq && l.pathN != 0)
            return stop("not in the reference yet", "an array placement new-expression creating an array of const elements in the storage of a subobject is not in the reference yet");
          // [basic.life]/2: the storage is reused before the new-initializer is evaluated
          reuseAt(l, ty);
          a = l.alloc;
        } else {
          if (static_cast<unsigned __int128>(n) * per > 1048576) {
            char m[300];
            snprintf(m, sizeof m, "an array new-expression's array object of %llu elements, %llu scalars, exceeds the machine's capacity of 1048576 (DESIGN.md component 1)",
                     static_cast<unsigned long long>(n), static_cast<unsigned long long>(n * per));
            return stop("limit", m);
          }
          ty = types.array(na.cq, na.elem, static_cast<u32>(n));
          a = allocRaw(ty, false);
          allocs[a].dynamic = true;
          allocs[a].arrayNew = true;
          // S75: the policy's array allocation overhead before the array object (Alloc::cookie, storageBaseAlign)
          allocs[a].cookie = arrayCookie(types[ty].inner);
          allocs[a].aligned = x.c != NONE;
          allocs[a].align = alignV;
          allocs[a].pad = repr::Pad::Indet;   // S81
          u32 an = allocs[a].cellN;
          for (u32 k = 0; k < an; k++) cells[allocs[a].cellFrom + k].indet = true;
          l = Loc{a, {}, 0};
        }
        // the array object's cells: from `i0` in its allocation (0 for an allocation of its own), `cn` of them
        u32 i0 = cellIndex(allocs[a].ty, l.path, l.pathN);
        u32 cn = static_cast<u32>(n * per);
        u32 k0 = static_cast<u32>(na.k);
        u32 rn = reads.n, wn = writes.n;
        // the cells of the elements from `i` to `j` zero-initialized ([dcl.init.general]/5)
        auto zeroElems = [&](u32 i, u32 j) {
          Vec<Cell> z;
          zeroCells(types.array(na.cq, na.elem, j - i), z);
          for (u32 q = 0; q < z.n; q++) cells[allocs[a].cellFrom + i0 + i * per + q] = z[q];
          free(z.p);
          // S81: a zero step of the machine; S83: it stands for the elements' aggregate initialization, a value-initialization's
          // zero-initialization being marked (TK::Padding set), so it changes no padding state (S87: before, trickPad's union case)
        };
        // the element `j`'s place
        auto elemLoc = [&](u32 j, Loc& el) {
          el = l;
          if (el.pathN >= kMaxPath) return stop("limit", "objects nested too deeply");
          el.path[el.pathN++] = j;
          return true;
        };
        u32 restFrom = static_cast<u32>(x.value2 >> 32), restN = static_cast<u32>(x.value2);
        bool good = initKnown([&] {
          if (na.zero) zeroElems(0, k0);
          for (u32 i = 0; i < x.argsN;) {
            u32 len = itemLen(x.argsFrom, x.argsN, i);
            if (!initItems(l, x.argsFrom + i, len, false, false)) return false;
            reads.n = rn;
            writes.n = wn;
            i += len;
          }
          // the later elements, whose construction by constructors has not begun until theirs (MODEL.md 9.1)
          for (u32 j = k0; j < n && na.restState != NONE; j++) {
            Loc el;
            if (!elemLoc(j, el) || !initItems(el, na.restState, 1, false, false)) return false;
          }
          for (u32 j = k0; j < n; j++) {
            if (na.restZero) zeroElems(j, j + 1);
            Loc el;
            if (!elemLoc(j, el)) return false;
            for (u32 i = 0; i < restN;) {
              u32 len = itemLen(restFrom, restN, i);
              if (!initItems(el, restFrom + i, len, false, false)) return false;
              reads.n = rn;
              writes.n = wn;
              i += len;
            }
          }
          return true;
        });
        if (!good) {
          // /27: the deallocation function called, the storage deallocated, then the exception goes on; S65: for operator
          // new[](std::size_t, std::align_val_t) [expr.delete]/9's, without an alignment parameter, whose precondition fails
          // S66: for the non-allocating form operator delete[](void*, void*), no action: the storage holds no object (vacate)
          if (unwinds(callDepth)) {
            if (first) emptyAgain(a);
            else if (placed) vacateArray(l, ty);
            else {
              // S78: as the single-object form's (deallocAlignWhy)
              char m[400];
              if (x.a == NONE)
                if (const char* w = deallocAlignWhy(m, kExcPathMissing, "the deallocation function of the new-expression's exception path",
                                                    na.deallocAlign, allocs[a]))
                  return ub("[new.delete.array]/10, [structure.specifications]/3.4", w);
              killAlloc(a);
            }
          }
          return false;
        }
        reads.n = rn;
        writes.n = wn;
        for (u32 q = 0; q < cn; q++) writes.push(key(a, i0 + q));
        // S66: a complete array of const elements a placement new-expression created, as S62's
        if (na.cq) {
          allocs[a].isConst = true;
          if (placed) allocs[a].constNew = true;
        }
        // /11: a pointer to the initial element, or past the end of an array of no elements
        Ptr p;
        p.kind = PK::Elem;
        p.alloc = a;
        p.pathN = l.pathN;
        for (u32 q = 0; q < l.pathN; q++) p.path[q] = l.path[q];
        p.idx = 0;
        p.bound = static_cast<u32>(n);
        out = ptrVal(p);
        return true;
      }
      // S64: an array delete expression ([expr.delete]; Machine.lean's `.deleteArray`)
      case TK::DeleteArray: {
        Ptr p;
        if (!evalPtr(x.a, old, rhs, p)) return false;
        if (p.kind == PK::Null) {
          if (cq) return notConst(NotConst::DeleteStorage);
          out = Val();
          return true;
        }
        auto mismatch = [&] {
          return ub("[expr.delete]/2", "an array delete expression whose operand is neither the null pointer value nor the pointer value a previous array new-expression whose allocation function was not a non-allocating form resulted in");
        };
        if (p.alloc >= allocs.n) return internal("bad allocation");
        // S69: an array in a region of an object's storage (Machine.lean's `.deleteArray`)
        if (allocs[p.alloc].region != NONE) {
          if (allocs[allocs[p.alloc].region].arrayNew)
            return stop("not in the reference yet", "an array delete expression of an array a placement new-expression created in a region of an array new-expression's storage is not in the reference yet");
          return mismatch();
        }
        // S75 (deleteArrayReuse in Machine.lean): an array of unsigned char that provided storage for the objects a reuse created,
        // within its lifetime, or an array whose elements are within their lifetimes, the ended objects all within them
        bool keep = false;
        if (allocs[p.alloc].reused != NONE) {
          TypeId t = unqual(allocs[p.alloc].ty);
          bool uchar = types[t].kind == TyKind::Array && types.isBasic(unqual(types[t].inner), Basic::UChar);
          keep = true;
          for (u32 i = allocs[p.alloc].ended; i != NONE && keep; i = endedEntries[i].next)
            if (endedEntries[i].pathN == 0 || (!uchar && endedEntries[i].pathN < 2)) keep = false;
        }
        if (allocs[p.alloc].reused != NONE && !keep) {
          u32 z[1] = {0};
          const Alloc& ra = allocs[p.alloc];
          if ((listHas(ra.reused, z, 0, false) && !listHas(ra.partly, z, 0, false)) || listHas(ra.reused, z, 1, false))
            return ub("[basic.life]/7", "a pointer to an object whose storage a placement new-expression reused for an object not nested within it, its lifetime ended ([basic.life]/2), used as the operand of a delete-expression");
          return stop("not in the reference yet", "an array delete expression of an array part of whose storage a placement new-expression reused for an object not nested within it is not in the reference yet");
        }
        if (!allocs[p.alloc].dynamic) {
          if (cq) return notConst(NotConst::DeleteStorage);
          return mismatch();
        }
        if (!allocs[p.alloc].live) {
          if (allocs[p.alloc].callFreed)
            return ub("[new.delete.array]/9, [structure.specifications]/3.4", "a delete-expression whose operand points into storage a call of a deallocation function already deallocated");
          return ub("[new.delete.array]/9, [structure.specifications]/3.4", "a delete-expression whose operand points into storage a delete-expression already deallocated");
        }
        if (!allocs[p.alloc].arrayNew) return mismatch();
        TypeId aty = allocs[p.alloc].ty;
        TypeId dt = types[aty].inner;
        if (p.kind == PK::Elem && p.pathN == 0) {
          if (p.idx != 0 || p.bound != types[aty].bound) return mismatch();
          // /3: the elements' dynamic type similar to the static type
          if (unqual(dt) != unqual(static_cast<TypeId>(x.value)))
            return ub("[expr.delete]/3", "an array delete expression whose static type of the elements is not similar to their dynamic type");
          Loc l{p.alloc, {}, 0};
          if (needsDtor(dt)) {
            if (!destroyObj(l, aty)) return false;
          } else if (!checkDestroyEnded(l))
            return false;
        } else if (p.kind == PK::Whole && !p.past && p.pathN >= 2 && p.path[0] == 0) {
          // a pointer to a base class subobject of the first element (/3)
          Loc l{p.alloc, {}, p.pathN};
          for (u32 i = 0; i < p.pathN; i++) l.path[i] = p.path[i];
          bool bases = true;
          for (u32 i = 1; i < l.pathN && bases; i++) bases = baseStep(l, i);
          if (bases) return ub("[expr.delete]/3", "an array delete expression whose static type of the elements is not similar to their dynamic type");
          return mismatch();
        } else
          return mismatch();
        // S65: [new.delete.array]/10's precondition (Machine.lean's comment)
        // S78: for elements with new-extended alignment one with an alignment parameter, passed their alignment
        {
          char m[400];
          if (const char* w = deallocAlignWhy(m, "an array delete expression whose deallocation function has no alignment parameter ([expr.delete]/9: the type has no new-extended alignment), for storage an allocation function with an alignment parameter returned",
                                              "the deallocation function of the array delete expression", x.value2 >> 32, allocs[p.alloc]))
            return ub("[new.delete.array]/10, [structure.specifications]/3.4", w);
        }
        // /6, /7, [new.delete.array]/11, /13: the storage deallocated, its duration ended
        killAlloc(p.alloc);
        out = Val();
        return true;
      }
      // S63: a single-object delete expression ([expr.delete]; Machine.lean's `.deleteObj`)
      case TK::DeleteObj: {
        Ptr p;
        if (!evalPtr(x.a, old, rhs, p)) return false;
        p = canonStart(p);   // S68: the start of storage reused for an object of another type
        // /5, /6: no destructor, no deallocation function for the null pointer value; in the constant mode the bullet
        if (p.kind == PK::Null) {
          if (cq) return notConst(NotConst::DeleteStorage);
          out = Val();
          return true;
        }
        auto mismatch = [&] {
          return ub("[expr.delete]/2", "a single-object delete expression whose operand is neither the null pointer value nor a pointer to an object a non-array new-expression created or to a base class subobject of one");
        };
        if (p.alloc >= allocs.n) return internal("bad allocation");
        // S69: an object in a region of an object's storage: its storage root decides (Machine.lean's `.deleteObj`)
        u32 ra;
        u64 rbase;
        regionBase(p.alloc, ra, rbase);
        bool inRegion = allocs[p.alloc].region != NONE;
        if (inRegion) {
          const Alloc& rl = allocs[ra];
          if (!rl.live) {
            if (rl.callFreed)
              return ub("[new.delete.single]/10, [structure.specifications]/3.4", "a delete-expression whose operand points into storage a call of a deallocation function already deallocated");
            if (rl.dynamic)
              return ub("[new.delete.single]/10, [structure.specifications]/3.4", "a delete-expression whose operand points into storage a delete-expression already deallocated");
          }
          if (rl.arrayNew || (rl.call && rl.callArr))
            return stop("not in the reference yet", "a single-object delete expression of an object a placement new-expression created in a region of the storage of an array new-expression or of operator new[] is not in the reference yet");
          if (!rl.dynamic && !rl.call) return mismatch();
        }
        // S67: or storage an allocation function call returned, with the object a placement new-expression created there
        if (!inRegion && !allocs[p.alloc].dynamic && !allocs[p.alloc].call) {
          if (cq) return notConst(NotConst::DeleteStorage);
          return mismatch();
        }
        // S68: holding no object, none a new-expression created whatever implicit object creation created; holding an
        // array implicit object creation created, a stop
        if (allocs[p.alloc].noObj && allocs[p.alloc].live)
          return ub("[expr.delete]/2", "a single-object delete expression whose operand points into storage an allocation function call returned, to no object a new-expression created: whatever objects implicit object creation created there ([intro.object]/13, /16), the pointer value did not result from a new-expression");
        // S71 (Machine.lean's `viaElem`): the first element of an implicitly created array a placement new-expression created
        bool viaElem = false;
        if (allocs[p.alloc].implicit && allocs[p.alloc].live) {
          bool first = (p.kind == PK::Whole && !p.past && p.pathN == 0) || (p.kind == PK::Elem && p.pathN == 0 && p.idx == 0);
          if (!first)
            return ub("[expr.delete]/2, [new.delete.single]/10", "a single-object delete expression whose operand points into storage an allocation function call returned, not to its start, where implicit object creation created objects: whatever objects it created, the operand is not a pointer value a new-expression resulted in, or the deallocation function is not passed the start of the block");
          if (!allocs[p.alloc].placedFirst)
            return ub("[expr.delete]/2", "a single-object delete expression whose operand points to the object implicit object creation created at the start of storage an allocation function call returned: whatever objects it created there ([intro.object]/13, /16), none is one a new-expression created");
          TypeId et = types[allocs[p.alloc].ty].kind == TyKind::Array ? types[allocs[p.alloc].ty].inner : allocs[p.alloc].ty;
          if (unqual(et) != unqual(static_cast<TypeId>(x.value)))
            return stop("not in the reference yet", "a delete-expression whose static type is not the type of the object a placement new-expression created at the start of storage whose objects implicit object creation created is not in the reference yet");
          viaElem = true;
        }
        if (!allocs[p.alloc].live) {
          if (allocs[p.alloc].callFreed)
            return ub("[new.delete.single]/10, [structure.specifications]/3.4", "a delete-expression whose operand points into storage a call of a deallocation function already deallocated");
          return ub("[new.delete.single]/10, [structure.specifications]/3.4", "a delete-expression whose operand points into storage a delete-expression already deallocated");
        }
        // S64: the array object or an element of one an array new-expression created
        if (allocs[p.alloc].arrayNew)
          return ub("[expr.delete]/2", "a single-object delete expression whose operand is a pointer value that resulted from an array new-expression, not from a non-array new-expression");
        if (!viaElem && (p.kind != PK::Whole || p.past)) return mismatch();
        Loc l{p.alloc, {}, p.pathN};
        for (u32 i = 0; i < p.pathN; i++) l.path[i] = p.path[i];
        if (viaElem) {
          l.pathN = 1;
          l.path[0] = 0;
        } else if (L.anyVirtual) {
          u32 cp[kMaxPath], cn;
          if (!L.canon(types, allocs[l.alloc].ty, l.path, l.pathN, cp, cn, kMaxPath)) return stop("limit", "objects nested too deeply");
          for (u32 i = 0; i < cn; i++) l.path[i] = cp[i];
          l.pathN = cn;
        }
        // the object created, or one of its base class subobjects
        for (u32 i = 0; i < l.pathN && !viaElem; i++)
          if (!baseStep(l, i)) return mismatch();
        // S69: [basic.life]/7's delete-expression bullet for an object whose storage a reuse took (Alloc::reused)
        {
          int ec = endedCase(l);
          if (ec == 2) return partlyStop();
          if (ec == 1 && listHas(allocs[l.alloc].reused, l.path, l.pathN, true))
            return ub("[basic.life]/7", "a pointer to an object whose storage a placement new-expression reused for an object not nested within it, its lifetime ended ([basic.life]/2), used as the operand of a delete-expression");
        }
        TypeId sty = static_cast<TypeId>(x.value);
        if (unqual(typeAt(allocs[l.alloc].ty, l.path, l.pathN)) != unqual(sty))
          return stop("not in the reference yet", "a delete-expression whose operand points to an object of another type than its static type is not in the reference yet");
        // /3
        if (l.pathN != 0 && !viaElem && x.vcall == 0)
          return ub("[expr.delete]/3", "a single-object delete expression whose static type is not similar to the dynamic type of the object to be deleted, and has no virtual destructor");
        if (x.flag) {
          // /5: the destructor invoked, with the member-call checks; a virtual one's final overrider (/10)
          CState st;
          if (endedAlong(l) || (stateOf(l, st) && (st == CState::StartedDestructing || st == CState::DestructingBases || st == CState::Destructed)))
            return ub("[class.dtor]/18", "a destructor invoked for an object whose lifetime has ended");
          if (!checkLifetimeCall(l)) return false;
          Loc tl = l;
          if (x.vcall != 0) {
            lookup::ClassId dc{};
            DynPhase ph = DynPhase::Started;
            Ptr dq;
            Loc dobj = l;
            if (!readDyn(l, dc, ph, dq, &dobj)) return ub("[basic.life]/7", "a member function called for an object outside its lifetime");
            if (ph == DynPhase::Started)
              return ub("[class.base.init]/18", "a member function called before the mem-initializers for base classes have completed");
            lookup::FunId fid = x.fn;
            const FinalOverrider* entry = nullptr;
            bool conv = true;
            if (!virtualFinal(x, l, dc, ph, dq, dobj, fid, tl, entry, conv)) return false;
          }
          TypeId tt = typeAt(allocs[tl.alloc].ty, tl.path, tl.pathN);
          if (types[tt].kind != TyKind::Class) return internal("the final overrider of a destructor for an object that is not of a class type");
          bool mostDerived = tl.pathN == 0 || !baseStep(tl, tl.pathN - 1);
          if (!destroyClass(tl, types[tt].cls, mostDerived)) return false;
        }
        // S65: [new.delete.single]/11's precondition (Machine.lean's comment)
        // S78: for a virtual destructor the deallocation function selected at the point of definition of the dynamic type's
        // virtual destructor ([expr.delete]/8, [class.dtor]/15: Program::vdeallocs), the most derived object's class
        {
          u64 da = x.value2 >> 32;
          if (x.vcall != 0) {
            TypeId mt = viaElem ? typeAt(allocs[l.alloc].ty, l.path, 1) : allocs[l.alloc].ty;
            if (types[mt].kind == TyKind::Class)
              for (u32 i = 0; i < prog.vdeallocs.n; i++)
                if (prog.vdeallocs[i].cls == types[mt].cls) {
                  da = prog.vdeallocs[i].align;
                  break;
                }
          }
          char m[400];
          if (const char* w = deallocAlignWhy(m, "a delete-expression whose deallocation function has no alignment parameter ([expr.delete]/9: the type has no new-extended alignment), for storage an allocation function with an alignment parameter returned",
                                              "the deallocation function of the delete-expression", da, allocs[ra]))
            return ub("[new.delete.single]/11, [structure.specifications]/3.4", w);
        }
        // S69: for an object in a region of its storage root's storage, the root's block, at the deleted object's address
        if (rbase != 0)
          return ub("[new.delete.single]/10, [structure.specifications]/3.4", "a delete-expression whose deallocation function is called with the address of an object a placement new-expression created inside a block of memory operator new allocated, not the address of the block");
        // S67: storage an allocation function call returned: operator delete(void*, std::size_t) with the size of the deleted
        // object, the preconditions of [new.delete.single]/10, /11; S69: storage a single-object new-expression obtained for an
        // object of another type
        if (allocs[ra].call || inRegion) {
          if (allocs[ra].call && allocs[ra].callArr)
            return ub("[new.delete.single]/10, [structure.specifications]/3.4", "a delete-expression whose deallocation function operator delete is called for a block of memory operator new[], not operator new, allocated");
          u64 sz = sizeOf(viaElem ? typeAt(allocs[l.alloc].ty, l.path, 1) : allocs[l.alloc].ty);   // S71: the element's
          u64 n = allocs[ra].call ? allocs[ra].callN : sizeOf(allocs[ra].ty);
          if (sz != n) {
            char m[400];
            snprintf(m, sizeof m, "a delete-expression whose deallocation function's size argument, the size %llu of the deleted object ([expr.delete]/10), is not the size argument %llu passed to the allocation function that returned the storage",
                     static_cast<unsigned long long>(sz), static_cast<unsigned long long>(n));
            return ub("[new.delete.single]/11, [structure.specifications]/3.4", m);
          }
        }
        // /6, [new.delete.single]/15: the storage deallocated, its duration ended (S69: the storage root's, with every object
        // in it)
        killAlloc(ra);
        out = Val();
        return true;
      }
      // S61: a pseudo-destructor call ([expr.call]/4): it destroys the scalar object the object expression denotes; a
      // prvalue's is evaluated with no effect ([expr.prim.id.dtor]/3)
      case TK::PseudoDtor: {
        if (!x.flag) {
          Val v;
          if (!evalR(x.a, old, rhs, v)) return false;
          out = Val();
          return true;
        }
        Loc l;
        // S68: the object at the start of storage an allocation function call returned, by its type
        if (!evalL(x.a, old, rhs, l) || !resolveAt(l, static_cast<TypeId>(x.value)) || !live(l.alloc)) return false;
        if (outsideOf(l.alloc) || isUnspec(l.alloc)) return notConst(NotConst::Destruction);
        endLifetime(l);
        out = Val();
        return true;
      }
      // [expr.typeid]/4: the type_info object of the dynamic type; /3: the null pointer value as the operand
      // of `*` throws the exception semantic analysis decided (Program::badTypeid)
      case TK::TypeidDyn: {
        Ptr p;
        if (!evalPtr(x.a, old, rhs, p)) return false;
        if (p.kind == PK::Null && x.flag) {
          // S56: in the constant mode, [expr.const.core]/2's "a construction of an exception object" (BadTypeid)
          if (cq) return notConst(NotConst::BadTypeid);
          if (prog.badTypeid == NONE) return internal("a typeid of the null pointer value without the exception it throws");
          Val v;
          if (!evalR(prog.badTypeid, old, rhs, v)) return false;
          return internal("a throw-expression that completed");
        }
        lookup::ClassId d;
        if (!typeidClass(x.cls, p, d)) return false;
        Loc l;
        if (!typeInfoLoc(types.classT(d), l)) return false;
        out = ptrVal(addrOf(l));
        return true;
      }
      case TK::ThrowE: {
        if (cq) return constThrow();
        // [except.throw]/3: the exception object, an object with dynamic storage duration, copy-initialized
        // from the operand ([expr.throw]/2); /6: uncaught once its initialization is complete. One whose
        // initialization an exception leaves is not constructed: that exception goes on
        u32 a = alloc(static_cast<TypeId>(x.value), false);
        // [class.temporary]/6: the temporaries its initialization extends (its reference members', S45) are the
        // exception object's (ownedBy), destroyed just after it, and just after it is not constructed when an
        // exception leaves its initialization ([except.ctor]/3, as a reference variable's)
        u32 mark = extended.n;
        bool ok = initSub(Loc{a, {}, 0}, x.a);
        for (u32 k = mark; k < extended.n; k++) ownedBy.push(OwnedBy{a, extended[k]});
        extended.n = mark;
        if (!ok) {
          if (unwinds(callDepth)) killAlloc(a);
          destroyOwned(a, false, callDepth);
          return false;
        }
        return raise(a);
      }
      case TK::Rethrow:
        if (cq) return constThrow();
        // [expr.throw]/3: the currently handled exception ([except.handle]/10) is rethrown, with its
        // exception object, and is uncaught again ([except.throw]/7)
        if (caughtObjs.n == 0) return terminate("a throw-expression with no operand is evaluated when no exception is being handled ([expr.throw]/3)");
        return raise(caughtObjs[caughtObjs.n - 1]);
      // [except.handle]/15: the value of the exception object, converted by the match ([except.handle]/3)
      case TK::CaughtValue: return caughtValue(static_cast<TypeId>(x.value), out);
      case TK::ThisPtr: out = thisVal; return true;
      case TK::Ctor: case TK::Inherit: return noResult();
      case TK::Inherited: return internal("an inherited constructor outside its initialization");
      case TK::SetDynamic: case TK::SetState: case TK::EndActive: case TK::Uninit: case TK::Padding: return internal("a step of construction outside an initialization");
      case TK::Target: return internal("the initialization by a target constructor outside an initialization");
      case TK::FullStart: case TK::FullEnd: return internal("the mark of a full-expression outside a list of initializations");
      // the assignment of a base class subobject by an implicitly-defined assignment operator, which
      // does not assign its virtual base class subobjects (TFun.vbody, policy VBaseAssign::Once)
      case TK::AsBase:
        if (prog.exprs[x.a].kind == TK::MCall) return invoke(x.a, nullptr, out, false);
        return internal("the initialization of a base class subobject outside an initialization");
      default:
        return internal("lvalue used as a prvalue");
    }
  }

  // A call, [expr.call]: of a function, or of a member function for the object a glvalue
  // designates; a function returning a class initializes `*result`.
  // `argsFirst`: 1 or 0 to override an MCall's own `flag`, for an operator function called in operator
  // notation whose operands are unsequenced (TK::OpCall); -1 for the node's.
  // The final overrider a virtual call `x` (an MCall, or S61's DtorCall) for the subobject at `l` runs ([expr.call]/2,
  // [class.virtual]/2), from the record of its dynamic type (`dc`, `ph`, `dq`, the recorded class's object `dobj`), with
  // [class.cdtor]/4's and [class.base.init]/18's checks: the function in `fid`, the object `this` points to in `tl`, the
  // table's entry (virtualFinal in Machine.lean; S61: factored out of invoke).
  bool virtualFinal(const TExpr& x, const Loc& l, lookup::ClassId dc, DynPhase ph, const Ptr& dq, const Loc& dobj,
                    lookup::FunId& fid, Loc& tl, const FinalOverrider*& entry, bool& conv) {
    // [class.cdtor]/4: during the construction or destruction of the object of class `dc`, a
    // virtual call through an explicit class member access whose object expression refers to an
    // object of a class derived from `dc` is undefined; through `(*this)`, [I] it calls the final
    // overrider in `dc` if `dc` has one
    if (x.vcall == 2 && !derivesFrom(dc, x.vcls)) {
      return ub("[class.cdtor]/4", "a virtual function called through an object expression that refers to the complete object of the object under construction or destruction, not to it or a base class subobject of it");
    }
    // [class.base.init]/18: the record, shared with a base class subobject, holds that base class
    // constructed: the object's own constructor has not completed its base class subobjects'
    // initializations
    if (ph == DynPhase::Constructed && !(dc == x.cls) && derivesFrom(x.cls, dc)) {
      return ub("[class.base.init]/18", "a member function called before the mem-initializers for base classes have completed");
    }
    // the subobject of the function's class called on, by its canonical path `sub` in a most
    // derived object of the recorded class (MODEL.md 14 [I]): the record's path without the way
    // down the primary bases to the record; the recorded class's object is at the record's `dobj`,
    // and the subobject called on is its subobject at `sub`, through a virtual base class the most
    // derived object's
    Loc rp = l;
    rp.pathN = 0;
    recordPath(x.cls, rp);
    // where the subobject called on stands to the recorded class's object (recordSub in
    // Machine.lean): `dq` is `sub` then `rp`, the subobject being the object's subobject at `sub`;
    // or `rp` is `rel` then `dq`, the subobject containing the object at `rel`
    auto endsWith = [](const u32* a, u32 an, const u32* b, u32 bn) {
      if (an < bn) return false;
      for (u32 i = 0; i < bn; i++)
        if (a[an - bn + i] != b[i]) return false;
      return true;
    };
    if (endsWith(dq.path, dq.pathN, rp.path, rp.pathN)) {
      u32 subN = dq.pathN - rp.pathN;
      Loc at;
      if (!extend(dobj, dq.path, subN, at)) {
          return false;
      }
      bool fits = at.alloc == l.alloc && at.pathN == l.pathN;
      for (u32 i = 0; fits && i < l.pathN; i++) fits = at.path[i] == l.path[i];
      if (!fits) {
          return internal("a record of the dynamic type that does not belong to the object");
      }
      for (u32 i = 0; i < prog.vtables.n && !entry; i++) {
        const VTable& vt = prog.vtables[i];
        if (!(vt.cls == dc)) continue;
        for (u32 k = 0; k < vt.n && !entry; k++) {
          const FinalOverrider& o = prog.overriders[vt.from + k];
          bool same = o.fn == x.fn && o.subN == subN;
          for (u32 j = 0; same && j < subN; j++) same = o.sub[j] == dq.path[j];
          if (same) entry = &o;
        }
      }
    } else if (endsWith(rp.path, rp.pathN, dq.path, dq.pathN)) {
      // [I] (MODEL.md 14) the record, shared down the primary base classes, holds a base class whose
      // destructor runs, reached through a call of a member function of the class called on (`f()`
      // in it, not an explicit class member access, which /4 makes undefined above): the final
      // overrider in that base class of the function `x.fn` overrides there ([class.cdtor]/4's first
      // sentence; overriddenEntry in Machine.lean)
      u32 relN = rp.pathN - dq.pathN;
      Loc at, ob;
      bool fits = !(dc == x.cls) && derivesFrom(x.cls, dc) && extend(l, rp.path, relN, at) && extend(dobj, nullptr, 0, ob);
      fits = fits && at.alloc == ob.alloc && at.pathN == ob.pathN;
      for (u32 i = 0; fits && i < at.pathN; i++) fits = at.path[i] == ob.path[i];
      if (!fits) {
          return internal("a record of the dynamic type that does not belong to the object");
      }
      const VTable* dt = nullptr;
      const VTable* ct = nullptr;
      for (u32 i = 0; i < prog.vtables.n; i++) {
        if (!dt && prog.vtables[i].cls == dc) dt = &prog.vtables[i];
        if (!ct && prog.vtables[i].cls == x.cls) ct = &prog.vtables[i];
      }
      for (u32 k = 0; dt && k < dt->n && !entry; k++) {
        const FinalOverrider& o = prog.overriders[dt->from + k];
        bool prefix = o.subN <= dq.pathN;
        for (u32 j = 0; prefix && j < o.subN; j++) prefix = o.sub[j] == dq.path[j];
        bool overrides = false;
        for (u32 m = 0; prefix && ct && m < ct->n && !overrides; m++) {
          const FinalOverrider& c = prog.overriders[ct->from + m];
          overrides = c.fn == o.fn && c.final_ == x.fn;
        }
        if (prefix && overrides) entry = &o;
      }
      if (entry) {
        const TFun* fe = defn(entry->final_);
        const TFun* f0 = defn(x.fn);
        if ((fe == nullptr) != (f0 == nullptr) || (fe && !(fe->ret == f0->ret))) {
              return stop("limit", "a virtual call during destruction whose final overrider in the class under destruction has another return type is not modelled");
        }
        conv = false;
      }
    } else {
      return internal("a record of the dynamic type that does not belong to the object");
    }
    if (!entry) {
      return ub("[class.cdtor]/4", "a virtual call during destruction of a function that the class under destruction does not have");
    }
    // [class.abstract]/6: a virtual call of a pure virtual function, from a constructor or
    // destructor of an abstract class
    if (entry->pure) {
      return ub("[class.abstract]/6", "a virtual call of a pure virtual function");
    }
    fid = entry->final_;
    // `this`: the final overrider's subobject of the recorded class's object, through a virtual base
    // class the most derived object's (the Itanium `this` adjustment by the virtual base offset)
    if (!extend(dobj, entry->thisP, entry->thisN, tl)) {
      return false;
    }
    return true;
  }
  bool invoke(u32 e, const Loc* result, Val& out, bool complete = true, int argsFirst = -1) {
    const TExpr y = prog.exprs[e];
    if (y.kind != TK::CallPtr) return invokeX(y, result, out, complete, argsFirst);
    // S92, [expr.call]/1, /8 (Machine.lean's `.callPtr`): the postfix-expression first, then the call of the function the
    // pointer points to, as a call of it by name; the null pointer value points to no function
    Val fp;
    if (!evalR(y.a, Val{}, Val{}, fp)) return false;
    if (fp.kind == VK::Ptr && fp.p.kind == PK::Null)
      return ub("[expr.call]/1", "a call through the null pointer value of a pointer to function, which points to no function");
    if (fp.kind != VK::Fn) return internal("a call through a value that is no pointer to function");
    TExpr c = y;
    c.kind = TK::Call;
    c.fn = fp.fn;
    return invokeX(c, result, out, complete, argsFirst);
  }
  bool invokeX(const TExpr x, const Loc* result, Val& out, bool complete, int argsFirst) {
    Depth d(*this);
    if (!d.ok) return false;
    const TFun* f = callee(x);
    Val self;
    const FinalOverrider* covariant = nullptr;
    // [expr.call]/8: the order of the initializations of the parameters is the one semantic
    // analysis recorded; in the constant mode lexical ([intro.execution]/16, S52)
    if (x.seq == Seq::Unset && !cq) return undecided();
    if (cq) {
      // S56: [type.info]'s operator== of the implementation's std::type_info compares the types (constTypeInfoEq); every
      // other member function is invoked as at run time, the invocation checked below (constMember; before, a stop)
      if (x.kind == TK::MCall) {
        if (cq->typeInfoEq() == x.fn) return constTypeInfoEq(x, f, out, argsFirst < 0 ? x.flag : argsFirst == 1);
      } else if (!constInvoke(x.fn, f)) {
        return false;
      }
    }
    Vec<u32> params;
    bool early = x.kind == TK::MCall && (argsFirst < 0 ? x.flag : argsFirst == 1);
    if (x.kind == TK::MCall) {
      // [expr.call]/8: the postfix-expression, with its object expression, is sequenced
      // before the arguments; in operator notation the operands are sequenced as for the
      // built-in operator, for `=` the right one first ([over.match.oper]/2, [expr.assign]/1)
      if (early) {
        if (!f) return internal("no definition of the called function");
        if (!initParams(x, f, params)) {
          endParams(params, false, callDepth);
          free(params.p);
          return false;
        }
      }
      // the object the object expression refers to, then its conversions to the class of the selected
      // function, the member accesses of base class subobjects semantic analysis applied for the call
      // ([class.base.init]/18, [class.cdtor]/4; peelBases in Machine.lean)
      Vec<u32> peeled;
      u32 oe = x.a;
      while (peeled.n < 1000 && prog.exprs[oe].kind == TK::Member) {
        const ClassLayout* pc = L.cls(prog.exprs[oe].cls);
        if (!pc || prog.exprs[oe].value2 >= pc->nbases) break;
        peeled.push(oe);
        oe = prog.exprs[oe].a;
      }
      Loc l, ol;
      // S68: the object at the start of storage an allocation function call returned, by the object expression's class
      bool ok = evalL(oe, Val(), Val(), l) &&
                resolveAt(l, types.classT(peeled.n > 0 ? prog.exprs[peeled[peeled.n - 1]].cls : x.cls));
      ol = l;
      for (u32 i = peeled.n; ok && i > 0; i--)
        ok = memberStep(l, prog.exprs[peeled[i - 1]].cls, static_cast<u32>(prog.exprs[peeled[i - 1]].value2));
      free(peeled.p);
      ok = ok && live(l.alloc);
      TypeId at = ok ? typeAt(allocs[l.alloc].ty, l.path, l.pathN) : 0;
      if (!ok) {
        free(params.p);
        return false;
      }
      // [basic.life]/7, /8: a member function is not called for an object outside its lifetime
      // (checked by `live`); [expr.ref]/10: the object expression designates an object of its class
      if (types[at].kind != TyKind::Class || types[at].cls != x.cls) {
        free(params.p);
        return ub("[expr.ref]/10", "a member function called through a glvalue that does not designate an object of the class");
      }
      // in the constant mode (S56), [expr.const.core]/2: "an invocation of a virtual function for an object whose dynamic
      // type is constexpr-unknown" (dynUnknownAt); a non-virtual call on it is invoked, its lifetime including the
      // evaluation ([expr.const.core]/9)
      int unk = cq ? dynUnknownAt(l.alloc) : 0;
      if (unk && x.vcall != 0) {
        free(params.p);
        if (unk == 1) return notConst(NotConst::VirtualUnknown);
        return notConst(NotConst::NotYet, "a virtual call for an object not usable in constant expressions reached through a pointer value or a reference usable in constant expressions, whose dynamic type the subset reads as constexpr-unknown ([expr.const.core]/2, /9; MODEL.md 9.2 [I])");
      }
      // an object of a polymorphic class records its dynamic type, or that it has none
      const ClassLayout* xl = L.cls(x.cls);
      bool hasDyn = xl && xl->dynamic && !unk, dynSet = false;
      lookup::ClassId dc{};
      DynPhase ph = DynPhase::Started;
      Ptr dq;
      Loc dobj = l;   // the object of the recorded class
      if (hasDyn) {
        dynSet = readDyn(l, dc, ph, dq, &dobj);
        // [basic.life]/7: outside its lifetime, and not under construction or destruction
        if (!dynSet) {
          free(params.p);
          return ub("[basic.life]/7", "a member function called for an object outside its lifetime");
        }
        // [class.base.init]/18: during a ctor-initializer, before the base class subobject is initialized
        if (ph == DynPhase::Started) {
          free(params.p);
          return ub("[class.base.init]/18", "a member function called before the mem-initializers for base classes have completed");
        }
      }
      // the function called: the one selected, or for a virtual call its final overrider in the
      // dynamic type ([expr.call]/2), from semantic analysis's table, with the number of base class
      // hops from its object down to the one designated and the conversion of its result
      lookup::FunId fid = x.fn;
      Loc tl = l;   // the object `this` points to
      const FinalOverrider* entry = nullptr;
      bool conv = true;   // the entry's conversion of a covariant result applies
      if (x.vcall == 0) {
        // [class.base.init]/18: a class whose constructor has not yet initialized its base class
        // subobject (its dynamic type is still a base class's)
        if (hasDyn && ph == DynPhase::Constructed && !derivesFrom(dc, x.cls)) {
          free(params.p);
          return ub("[class.base.init]/18", "a member function called before the mem-initializers for base classes have completed");
        }
      } else {
        if (!hasDyn) {
          free(params.p);
          return internal("a virtual call for an object of a class that is not polymorphic");
        }
        if (!virtualFinal(x, l, dc, ph, dq, dobj, fid, tl, entry, conv)) {
          free(params.p);
          return false;
        }
      }
      // the construction states (MODEL.md 9.1), for every class: [class.base.init]/18 for the object the
      // object expression refers to, [basic.life]/7 for the one called on, and [class.cdtor]/4 for a
      // virtual call through a sibling of the object under construction or destruction
      if (!checkBaseInit(ol) || !checkLifetimeCall(l) || (x.vcall == 2 && !checkSibling(ol))) {
        free(params.p);
        return false;
      }
      // in the constant mode, [expr.const.core]/2 for the invocation of the function called, for a virtual call its final
      // overrider (constMember, S56)
      if (cq && !constMember(fid)) {
        free(params.p);
        return false;
      }
      f = defn(fid);
      if (!f) {
        free(params.p);
        return internal("no definition of the called function");
      }
      // [expr.call]/7: the implicit object parameter refers to the object; `this` points to it, for
      // the final overrider to its object of the final overrider's class
      self = ptrVal(addrOf(tl));
      covariant = entry && conv && entry->ret.v != NONE ? entry : nullptr;
    } else if (!f) {
      // the one external function the machine models, by its name with C language linkage
      // ([dcl.link]/7): C's putchar writes the argument converted to unsigned char and returns it
      Val v;
      if (x.argsN != 1 || !evalR(prog.args[x.argsFrom], Val(), Val(), v)) return x.argsN == 1 ? false : internal("no definition of the called function");
      const lookup::Fun& k = prog.functions[x.fn];
      if (!(k.tag == lookup::FunKind::Free && k.name == Str("putchar") && k.cLinkage) || v.kind != VK::Int)
        return internal("no definition of the called function");
      if (!tick()) return false;
      u64 b = v.i & 0xff;
      output.push(static_cast<char>(b));
      out = intVal(b);
      return true;
    }
    bool good = early || initParams(x, f, params);
    if (good) {
      // [intro.execution]/12: the body of a called function does not interleave with the
      // caller's other evaluations, so its accesses do not count here
      Vec<u64> r0, w0;
      for (u32 i = 0; i < reads.n; i++) r0.push(reads[i]);
      for (u32 i = 0; i < writes.n; i++) w0.push(writes[i]);
      good = call(f, params, self, result, out, nullptr, complete);
      free(reads.p);
      free(writes.p);
      reads = r0;
      writes = w0;
    } else {
      endParams(params, false, callDepth);
    }
    free(params.p);
    // [class.virtual]/9: a covariant result converted to the return type of the function selected, a
    // pointer (or a reference) to its base class at the path recorded, by the conversion [conv.ptr]/3
    // (or [dcl.init.ref]/5) makes, through a virtual base class by the record of the result's object
    if (good && covariant && out.kind == VK::Ptr) {
      const TFun* sel = defn(x.fn);
      bool isRef = sel && types[sel->ret].kind == TyKind::Ref;
      Ptr r;
      if (!upcastPtr(covariant->ret, covariant->retPath, covariant->retN, out.p, !isRef, r)) return false;
      out = ptrVal(r);
    }
    return good;
  }

  // paramEnds in Machine.lean: whether the parameter `k` of the program is destroyed at the end of the full-expression
  // containing the call ([expr.call]/7), as the sequencing step decided it; in the constant mode (S55) as the policy
  // decides it for its type (Sequencing.withParamEnds: the snapshot is not sequenced yet).
  // S58: at termination (ProgQuery) the program is the executed one, sequenced.
  bool paramAtEnd(u32 k) const { return cq && !cq->sequenced() ? cq->paramAtEnd(prog.params[k].ty) : prog.params[k].atEnd; }
  static constexpr const char* libraryCall = "an invocation of a function of the implementation's library";
  // TExpr.byCtor in Elab.lean (Sema::byCtor): an initialization by a constructor, whose construction states begin
  // unconstructed (constEvalObj, S55).
  bool byCtor(u32 e, u32 fuel = 1000) const {
    if (e == NONE || fuel == 0) return false;
    const TExpr& x = prog.exprs[e];
    switch (x.kind) {
      case TK::Ctor: case TK::Inherit: case TK::Inherited: return true;
      case TK::SetState: return static_cast<CState>(x.op) == CState::Started;
      case TK::AsBase:
      case TK::InThis:
      case TK::Target: return byCtor(x.a, fuel - 1);
      default: return false;
    }
  }
  // constCtor in Machine.lean (S55): [expr.const.core]/2 for the invocation of the constructor `fn` that initializes the
  // object at `l`, before any step of it, by Env.callWhy at the point (the implicitly defined and defaulted ones Unknown,
  // constexpr, invoked; the implementation's library NotYet); an object of a polymorphic class or of a class with a
  // virtual base class not in the reference yet.
  bool constCtor(lookup::FunId fn, const Loc& l) {
    NotConst r = cq->callWhy(fn);
    if (r == NotConst::NotYet) return notConst(NotConst::NotYet, libraryCall);
    if (r != NotConst::ConstexprCall && r != NotConst::Unknown) return notConst(r);
    (void)l;   // S56: an object of a polymorphic class or of a class with a virtual base class too (its records set by the steps)
    return true;
  }
  // constMember in Machine.lean (S56): [expr.const.core]/2 for the invocation of the non-static member function `fn` a
  // member call invokes, for a virtual call its final overrider, by Env.callWhy at the point (an implicitly defined
  // assignment operator Unknown, constexpr, invoked; the implementation's library NotYet).
  bool constMember(lookup::FunId fn) {
    NotConst r = cq->callWhy(fn);
    if (r == NotConst::NotYet) return notConst(NotConst::NotYet, libraryCall);
    if (r != NotConst::ConstexprCall && r != NotConst::Unknown) return notConst(r);
    return true;
  }
  // constTypeInfoEq in Machine.lean (S56): type_info::operator== in the constant mode, on two type_info objects of the
  // evaluation, by the types they describe; the operands evaluated as a member call's.
  bool constTypeInfoEq(const TExpr& x, const TFun* f, Val& out, bool early) {
    if (!f) return internal("no definition of type_info::operator==");
    Vec<u32> params;
    Loc l;
    bool ok = true;
    if (early) ok = initParams(x, f, params);
    ok = ok && evalL(x.a, Val(), Val(), l);
    if (ok && !early) ok = initParams(x, f, params);
    if (!ok) {
      free(params.p);
      return false;
    }
    if (params.n != 1) {
      free(params.p);
      return internal("type_info::operator== without its parameter");
    }
    const Cell& c = cells[allocs[params[0]].cellFrom];
    killAlloc(params[0]);
    free(params.p);
    if (!c.init || c.v.kind != VK::Ptr) return internal("the argument of type_info::operator== without its reference");
    const Ptr q = c.v.p;
    TypeId t1 = 0, t2 = 0;
    bool f1 = false, f2 = false;
    for (u32 i = 0; i < ctinfos.n; i++) {
      if (ctinfos[i].alloc == l.alloc) t1 = ctinfos[i].ty, f1 = true;
      if (q.kind != PK::Null && ctinfos[i].alloc == q.alloc) t2 = ctinfos[i].ty, f2 = true;
    }
    if (!f1 || !f2) return notConst(NotConst::NotYet, "an operator== of type_info on an object that is not a type_info object of the evaluation");
    out = intVal(t1 == t2 ? 1 : 0);
    return true;
  }
  // constDtor in Machine.lean (S55): the same for the invocation of the user-provided destructor `fn` a plan runs.
  bool constDtor(lookup::FunId fn) {
    NotConst r = cq->callWhy(fn);
    if (r == NotConst::NotYet) return notConst(NotConst::NotYet, libraryCall);
    if (r != NotConst::ConstexprCall && r != NotConst::Unknown) return notConst(r);
    return true;
  }
  // Whether an object of the type is a pointer, a reference or a pointer to member (indirect in Machine.lean).
  bool indirect(TypeId ty) const {
    TyKind k = types[ty].kind;
    return k == TyKind::Ptr || k == TyKind::Ref || k == TyKind::MemPtr;
  }
  // In the constant mode (S52; constInvoke in Machine.lean), [expr.const.core]/2 for the invocation of the function
  // `fn` that is not a member function or is a static one: "an invocation of a non-constexpr function" and "an
  // invocation of an undefined constexpr function" by Env.callWhy, as semantic analysis says them at the point; the
  // implementation's library, and results of class type (slice 3), not in the reference yet.
  bool constInvoke(lookup::FunId fn, const TFun* f) {
    NotConst r = cq->callWhy(fn);
    if (r == NotConst::Unknown || r == NotConst::NotYet) return notConst(NotConst::NotYet, libraryCall);
    if (r != NotConst::ConstexprCall) return notConst(r);
    if (!f) return notConst(NotConst::NotYet, "an invocation of a constexpr function without its definition in the program's snapshot");
    // S53: parameters and results of pointer, reference and pointer to member type are passed and returned as the
    // machine passes them; parameters of class type are objects created within the evaluation; S55: a result of class
    // type initializes its result object in place (before, a stop)
    return true;
  }
  // Whether an object of the type is or has a subobject of a dynamic class (hasDynamic in Machine.lean, S53).
  bool hasDynamic(TypeId ty, u32 fuel = 1000) const {
    if (fuel == 0) return true;
    if (types[ty].kind == TyKind::Array) return hasDynamic(types[ty].inner, fuel - 1);
    if (types[ty].kind != TyKind::Class) return false;
    const ClassLayout* c = L.cls(types[ty].cls);
    if (!c) return true;
    if (c->dynamic) return true;
    for (u32 k = 0; k < c->membersN; k++)
      if (hasDynamic(L.member(*c, k), fuel - 1)) return true;
    return false;
  }
  // dynRecords in Machine.lean (S56): the records of the dynamic type of the object of type `ty` at `l` after its
  // construction completed, which the constant mode writes for an object whose construction it did not run (an outside
  // object usable in constant expressions): in each most derived object of a dynamic class within it, the object's class,
  // constructed, at each of its subobjects with a record of its own.
  // S60: within a union, in its active member only, by the union's record of it in its first cell (none for a union
  // without an active member).
  void dynRecords(const Loc& l, TypeId ty) {
    Vec<u32> paths;
    Vec<lookup::ClassId> cls;
    u32 pre[kMaxPath];
    struct ActCtx {
      Machine& m;
      const Loc& l;
    } actCtx{*this, l};
    auto act = [](void* ctx, const u32* q, u32 qn) -> u32 {
      ActCtx& a = *static_cast<ActCtx*>(ctx);
      Loc u = a.l;
      for (u32 j = 0; j < qn && u.pathN < kMaxPath; j++) u.path[u.pathN++] = q[j];
      const Alloc& al = a.m.allocs[u.alloc];
      const Cell& c = a.m.cells[al.cellFrom + a.m.cellIndex(al.ty, u.path, u.pathN)];
      if (!c.init || c.v.kind != VK::Int || static_cast<long long>(c.v.i) < 0) return 0xffffffffu;
      return static_cast<u32>(c.v.i);
    };
    L.dynObjs(types, ty, false, pre, 0, paths, cls, act, &actCtx);
    for (u32 i = 0, at = 0; i < cls.n; i++) {
      u32 n = paths[at++];
      Loc o = l;
      for (u32 j = 0; j < n && o.pathN < kMaxPath; j++) o.path[o.pathN++] = paths[at++];
      Vec<u32> owners;
      u32 q[kMaxPath];
      L.ownersOf(types, cls[i], q, 0, true, owners);
      setDyn(o, cls[i], DynPhase::Constructed, owners.p, owners.n);
      free(owners.p);
    }
    free(paths.p);
    free(cls.p);
  }
  // activeCells in Machine.lean (S53): member path[n] of the union at the first `n` steps of `l` active, its scalars
  // zero, as constant evaluation reads those no write reaches.
  void activeZero(const Loc& l, u32 n) {
    TypeId root = allocs[l.alloc].ty;
    u32 ti = cellIndex(root, l.path, n);
    u32 from = allocs[l.alloc].cellFrom;
    if (cells[from + ti].init && cells[from + ti].v.i == l.path[n]) return;
    cells[from + ti] = Cell{true, intVal(l.path[n])};
    u32 count = L.cellCount(types, typeAt(root, l.path, n));
    for (u32 j = 1; j < count; j++) cells[from + ti + j] = Cell{false, Val()};
    Vec<Cell> z;
    zeroCells(typeAt(root, l.path, n + 1), z);
    u32 mi = cellIndex(root, l.path, n + 1);
    for (u32 j = 0; j < z.n; j++) cells[from + mi + j] = z[j];
    free(z.p);
  }
  // valOfC in Machine.lean (S53): a constant value as the machine's value; a pointer into the allocation of its root, an
  // outside object (outsideVar) or a string literal object (constStr); a type_info object is not in the snapshot.
  bool valOfC(const ConstScalar& c, Val& out, u32 fuel) {
    if (c.k == ConstScalar::K::Int) {
      out = intVal(c.v);
      return true;
    }
    if (c.k == ConstScalar::K::MemPtr) {
      if (c.mpNull) {
        out = memPtrVal(Ptr());
        return true;
      }
      memptr::MemPtrV m;
      m.cls = c.mpCls;
      m.upN = c.upN;
      m.downN = c.downN;
      m.memberN = c.memberN;
      for (u32 i = 0; i < m.n() && i < kMaxPath; i++) m.steps[i] = c.mpSteps[i];
      out = memPtrVal(ofMemPtr(m));
      return true;
    }
    Ptr p;
    if (c.null) {
      out = ptrVal(p);
      return true;
    }
    // S92: a pointer to a function
    if (c.fn.v != NONE) {
      out = Val{};
      out.kind = VK::Fn;
      out.fn = c.fn;
      return true;
    }
    u32 a = 0;
    if (c.root == ConstScalar::Root::Obj) {
      if (!outsideVarF(c.obj, c.isStatic, a, fuel)) return false;
    } else if (c.root == ConstScalar::Root::Str) {
      a = constStr(c.strE, true, c.strEv);
    } else {
      // S56: the constant mode's type_info object of the type (before, a stop)
      Loc tl;
      if (!constTypeInfo(c.ti, tl)) return false;
      a = tl.alloc;
    }
    p.alloc = a;
    p.pathN = c.pathN;
    for (u32 i = 0; i < c.pathN; i++) p.path[i] = c.path[i];
    if (c.single) {
      p.kind = PK::Whole;
      p.past = c.idx == 1;
    } else {
      p.kind = PK::Elem;
      p.idx = c.idx;
      p.bound = c.bound;
    }
    out = ptrVal(p);
    return true;
  }
  // In the constant mode (S52, [expr.const.core]/9; outsideVar in Machine.lean): the object of a variable, or of a
  // temporary a reference extends, whose lifetime did not begin within the evaluation, "a specific instance of that
  // object ... whose lifetime and that of all subobjects ... includes the entire constant evaluation": an allocation
  // made the first time the evaluation names it (with static storage duration if `isStatic`, for the boundary), with
  // the values constant evaluation has if it is usable in constant expressions (the scalars no write reaches zero),
  // none otherwise, its reads and modifications then not constant (constRead, writeAt). S53: of class type too, each
  // write after the unions on its way are made to have the member it goes through active (activeZero), with values of
  // pointer and pointer to member type (valOfC; the objects they point into made outside objects in turn, each
  // registered before its values are converted); an object of a dynamic class is not in the reference yet (slice 3).
  bool outsideVarF(Obj id, bool isStatic, u32& a, u32 fuel, bool named = false) {
    // S55: the object whose initialization is evaluated, named in its own initializer
    if (cres && cresObj == id) { a = cresAlloc; return true; }
    for (u32 i = 0; i < outside.n; i++)
      if (outside[i].o == id) {
        // S56: named by an id-expression of the evaluation now, if not before
        if (named) outside[i].named = true;
        a = outside[i].alloc;
        return true;
      }
    if (fuel == 0) return notConst(NotConst::NotYet, "a chain of pointer values of objects whose lifetime did not begin within the evaluation too long for the constant mode");
    TypeId ty = 0;
    bool usable = false, ok = true;
    const char* why = "";
    Vec<ConstQuery::Scalar> vals;
    Vec<u32> paths;
    bool good = true;
    if (!cq->outside(id, ty, usable, vals, paths, ok, why))
      good = notConst(NotConst::NotYet, "an object whose lifetime did not begin within the evaluation, of a type the subset's constant evaluation does not know");
    // S56: one usable in constant expressions, whose dynamic type constant evaluation knows, gets the records of its
    // completed construction (dynRecords) after its cells; one not usable stops; S60: within a union, its active member's
    else if (usable && !ok)
      good = notConst(NotConst::NotYet, why);
    if (good) {
      a = allocRaw(ty, usable);
      outside.push(Outside{id, a, usable, isStatic, named});
      for (u32 i = 0; good && usable && i < vals.n; i++) {
        Loc l{a, {}, vals[i].pathN};
        for (u32 j = 0; j < vals[i].pathN; j++) l.path[j] = paths[vals[i].pathFrom + j];
        Val v;
        if (!valOfC(vals[i].c, v, fuel - 1)) {
          good = false;
          break;
        }
        for (u32 j = 0; j < l.pathN; j++)
          if (unionAt(l, j)) activeZero(l, j);
        // S57 (outsideCells): a union's record of its active member at its own path makes that member active, or none
        if (unionAt(l, l.pathN)) {
          if (v.kind != VK::Int) continue;
          if (static_cast<long long>(v.i) < 0) {
            u32 ti = cellIndex(ty, l.path, l.pathN);
            u32 count = L.cellCount(types, typeAt(ty, l.path, l.pathN));
            for (u32 j = 0; j < count; j++) cells[allocs[a].cellFrom + ti + j] = Cell{false, Val()};
          } else if (l.pathN < kMaxPath) {
            Loc m = l;
            m.path[m.pathN++] = static_cast<u32>(v.i);
            activeZero(m, l.pathN);
          }
          continue;
        }
        u32 idx = cellIndex(ty, l.path, l.pathN);
        cells[allocs[a].cellFrom + idx] = Cell{true, v};
      }
      if (good && usable) dynRecords(Loc{a, {}, 0}, ty);
    }
    free(vals.p);
    free(paths.p);
    return good;
  }
  bool outsideVar(Obj id, bool isStatic, u32& a, bool named = false) { return outsideVarF(id, isStatic, a, 1000, named); }
  // resultPtr in Const.lean (S53): at the boundary, the machine's pointer value as a constant value: the null pointer
  // value; into an outside object as its root (static as named), path, element and bound; into a string literal object
  // of the evaluation as its root; into an object created within the evaluation, TempResult for a temporary, not in the
  // reference yet for a live temporary the expression's own reference extends (S54), LocalResult otherwise.
  void resultPtr(const Ptr& p, ConstResult& out) const {
    out.c.k = ConstScalar::K::Ptr;
    if (p.kind == PK::Null) {
      out.ok = true;
      out.c.null = true;
      return;
    }
    out.c.null = false;
    out.c.pathN = p.pathN;
    for (u32 i = 0; i < p.pathN; i++) out.c.path[i] = p.path[i];
    out.c.single = p.kind == PK::Whole;
    out.c.idx = p.kind == PK::Whole ? (p.past ? 1 : 0) : p.idx;
    out.c.bound = p.kind == PK::Whole ? 1 : p.bound;
    // resultValIn (S55): into the result object constEvalObj evaluates, as into the variable's or temporary's object
    if (cres && p.alloc == cresAlloc) {
      out.ok = true;
      out.c.root = ConstScalar::Root::Obj;
      out.c.obj = cresObj;
      out.c.isStatic = cresStatic;
      return;
    }
    for (u32 i = 0; i < outside.n; i++)
      if (outside[i].alloc == p.alloc) {
        out.ok = true;
        out.c.root = ConstScalar::Root::Obj;
        out.c.obj = outside[i].o;
        out.c.isStatic = outside[i].isStatic;
        return;
      }
    for (u32 i = 0; i < cstrs.n; i++)
      if (cstrs[i].alloc == p.alloc) {
        out.ok = true;
        out.c.root = ConstScalar::Root::Str;
        out.c.strE = cstrs[i].e;
        out.c.strEv = cstrs[i].ev;
        return;
      }
    if (isUnspec(p.alloc)) {
      out.why = NotConst::UnknownRef;
      return;
    }
    // S63: into an object with dynamic storage duration, never constexpr-referenceable ([expr.const.init]/2)
    if (p.alloc < allocs.n && allocs[p.alloc].dynamic) {
      out.why = NotConst::DynamicResult;
      return;
    }
    // S56: into the constant mode's type_info object of a type, as the type_info object of that type
    for (u32 i = 0; i < ctinfos.n; i++)
      if (ctinfos[i].alloc == p.alloc) {
        out.ok = true;
        out.c.root = ConstScalar::Root::TypeInfo;
        out.c.ti = ctinfos[i].ty;
        return;
      }
    for (u32 i = 0; i < ctemps.n; i++)
      if (ctemps[i] == p.alloc) {
        out.why = NotConst::TempResult;
        return;
      }
    // S54: one a reference in an invoked function's body extends has ended with that reference's block (LocalResult); one
    // the evaluated expression's own reference extends is the declaration's, folded where its evaluation reaches it
    for (u32 i = 0; i < cextends.n; i++)
      if (cextends[i] == p.alloc && p.alloc < allocs.n && allocs[p.alloc].live) {
        out.why = NotConst::NotYet;
        snprintf(out.msg, sizeof out.msg, "%s", "a result pointing into a temporary a reference extends in the expression evaluated, which semantic analysis did not fold (CLAUDE.md \"Next\")");
        return;
      }
    out.why = NotConst::LocalResult;
  }

  // Function call, [expr.call]: the body runs with the parameters, already initialized.
  // `obj`: for a constructor, the object it initializes before its body.
  bool call(const TFun* f, const Vec<u32>& params, const Val& self, const Loc* result, Val& out,
            const Loc* obj = nullptr, bool complete = true, bool finish = true, bool keepParams = false) {
    Depth d(*this);
    if (!d.ok) return false;
    if (!tick()) return false;
    // [expr.const.core]/2, [implimits]: in the constant mode, recursive constexpr function invocations (S52; every
    // function the constant mode invokes is constexpr, invoke)
    if (cq && callDepth >= cq->depth) {
      char m[200];
      snprintf(m, sizeof m, "recursive constexpr function invocations [%u]", cq->depth);
      return notConst(NotConst::Limit, m);
    }
    u32 savedBase = frameBase, savedLocals = locals.n;
    frameBase = locals.n;
    for (u32 i = 0; i < params.n; i++) {
      locals.push(Bind{Obj::ofVar(prog.params[f->paramsFrom + i].var), params[i]});
      // [dcl.type.cv]/4: a const parameter is a const object, initialized before the body runs
      markConst(Obj::ofVar(prog.params[f->paramsFrom + i].var), params[i]);
    }
    Flow flow;
    Val ret;
    Val savedThis = thisVal;
    bool savedHas = hasResult;
    Loc savedResult = resultLoc;
    thisVal = self;
    hasResult = result != nullptr;
    if (result) resultLoc = *result;
    bool good = true;
    callDepth++;
    // [except.handle]/7: the search for a handler that leaves the body of a function with a non-throwing
    // exception specification ends there, in std::terminate
    u32 gid = guards.n;
    if (f->nothrow >= 0) guards.push(Guard{GK::Nothrow, NONE, callDepth, f->nothrow == 1});
    TypeId oty = obj ? typeAt(allocs[obj->alloc].ty, obj->path, obj->pathN) : 0;
    {
      // [except.ctor]/3: the initialization of the object by the constructor, its list and its body, an
      // exception terminating it destroying the subobjects known to be initialized (initKnown)
      auto run = [&] {
        bool g = true;
        // a constructor first initializes its object, each initialization a full-expression
        // ([class.base.init]/7, /15)
        if (obj) {
          Loc o = *obj;
          // [class.base.init]/7, /15: the virtual base class subobjects first, by the constructor of the most
          // derived object only; a delegating constructor's target runs as it does
          // an item is one initialization, or a full-expression of its own (itemLen)
          for (u32 i = 0; complete && i < f->vinitN && g; i += itemLen(f->vinitFrom, f->vinitN, i))
            g = full([&] { return initList(o, f->vinitFrom + i, itemLen(f->vinitFrom, f->vinitN, i), false); });
          bool asBase = f->delegates && !complete;
          for (u32 i = 0; i < f->initN && g; i += itemLen(f->initFrom, f->initN, i))
            g = full([&] { return initList(o, f->initFrom + i, itemLen(f->initFrom, f->initN, i), false, asBase); });
          if (!g) return false;
        }
        // an implicit assignment's virtual base class subobjects, for the object assigned only (TFun.vbody)
        if (g && complete && f->vbodyN > 0) g = execBlock(f->vbodyFrom, f->vbodyN, flow, ret);
        if (g) g = execBlock(f->bodyFrom, f->bodyN, flow, ret);
        // [except.ctor]/4: the compound-statement of a delegating constructor exits via an exception: the
        // object's destructor is invoked
        if (!g && obj && unwinds(callDepth) && f->delegates) {
          Loc o = *obj;
          g = cleanup([&] { return destroyObj(o, oty, complete); });
        }
        return g;
      };
      good = obj ? initKnown(run) : run();
    }
    // a constructor's steps after its body: its object's construction is complete, unless it runs as a
    // delegating constructor's target (MODEL.md 9.1)
    if (good && obj && finish) good = initList(*obj, f->finishFrom, f->finishN, false);
    if (f->nothrow >= 0) {
      guards.n = gid;
      good = terminateAt(gid, good);
    }
    callDepth--;
    thisVal = savedThis;
    hasResult = savedHas;
    resultLoc = savedResult;
    // [expr.call]/7: the parameters semantic analysis did not give to the full-expression end when the function
    // exits, also via an exception, each with the temporaries it owns (S45); an inherited constructor's with the
    // initialization by it (keepParams, inheritInto)
    if (!keepParams) {
      Vec<u32> own;
      for (u32 i = 0; i < params.n; i++)
        if (!paramAtEnd(f->paramsFrom + i)) own.push(params[i]);
      good = endParams(own, good, callDepth + 1, true) && good;
      free(own.p);
    }
    locals.n = savedLocals;
    frameBase = savedBase;
    if (!good) return false;
    if (flow == Flow::Return) { out = ret; return true; }
    if (types.isBasic(f->ret, Basic::Void)) { out = Val(); return true; }
    return ub("[stmt.return]/4", "flowing off the end of a function that returns a value");
  }

  // Statements of a block. Variables declared in it die at its end ([basic.stc.auto]/1).
  bool execBlock(u32 from, u32 n, Flow& flow, Val& ret) {
    Depth d(*this);
    if (!d.ok) return false;
    u32 savedLocals = locals.n;
    Vec<u32> made;
    bool good = execSeq(prog.lists.p + from, n, made, flow, ret);
    // [stmt.dcl]/2: the block's variables are destroyed in the reverse order of their
    // construction when control leaves it; [except.ctor]/2: also when an exception leaves it, those
    // constructed and not yet destroyed, in the reverse order of the completion of their construction
    if (good) good = destroyAll(made.p, made.n);
    else if (unwinds(callDepth)) good = cleanup([&] { return destroyAll(made.p, made.n); });
    free(made.p);
    locals.n = savedLocals;
    return good;
  }

  // `passed` (S79; execSeq in Machine.lean): a declaration whose initialization is not vacuous was passed over while jumping to a
  // label of the enclosing switch, so the label cannot follow it in the block ([stmt.dcl]/2, which semantic analysis rejects): an
  // internal error, never a silent path.
  bool execSeq(const u32* ids, u32 n, Vec<u32>& made, Flow& flow, Val& ret, bool* passedIn = nullptr) {
    flow = Flow::Normal;
    bool passedHere = false;
    bool& passed = passedIn ? *passedIn : passedHere;
    for (u32 i = 0; i < n; i++) {
      const TStmt& s = prog.stmts[ids[i]];
      if (s.kind == TS::Decl) {
        if (!tick()) return false;
        // automatic storage: the object starts with an erroneous value ([basic.indet]/1),
        // unless its initializer is a list, which value-initializes what it does not name;
        // a jump past the declaration leaves the object uninitialized ([stmt.dcl]/2)
        u32 a = alloc(s.ty, s.flag && !seeking);
        // S81: automatic storage duration: erroneous padding bits ([basic.indet]/1); the zero-initialization before an
        // aggregate initialization is the machine's, which changes no padding state (S87: before, trickPad's union case)
        allocs[a].pad = repr::Pad::Err;
        locals.push(Bind{s.obj, a});
        // [class.temporary]/6: the temporaries its initialization extends are destroyed with the reference, before
        // the objects of the block constructed before them ([class.temporary]/11), also when an exception leaves it
        u32 mark = extended.n;
        bool ok = seeking || full([&] { return initList(Loc{a, {}, 0}, s.listFrom, s.listN, true); });
        for (u32 k = mark; k < extended.n; k++) made.push(extended[k]);
        extended.n = mark;
        if (!ok) {
          // the variable is not constructed and is not destroyed (its subobjects known to be initialized
          // are, [except.ctor]/3, initKnown)
          if (unwinds(callDepth)) killAlloc(a);
          return false;
        }
        // [dcl.type.cv]/4: a const object from the end of its initialization
        if (!seeking) markConst(s.obj, a);
        made.push(a);
        if (seeking && (s.flag || s.listN > 0)) passed = true;
      } else if (s.kind == TS::Group) {
        if (!execSeq(prog.lists.p + s.listFrom, s.listN, made, flow, ret, &passed)) return false;
        if (flow != Flow::Normal) return true;
      } else {
        bool was = seeking;
        bool ok = exec(ids[i], flow, ret);
        if (passed && was && !seeking) return internal("a jump to a label past a declaration whose initialization is not vacuous ([stmt.dcl]/2)");
        if (!ok) return false;
        if (flow != Flow::Normal) return true;
      }
    }
    return true;
  }

  bool exec(u32 id, Flow& flow, Val& ret) {
    Depth d(*this);
    if (!d.ok) return false;
    const TStmt& s = prog.stmts[id];
    flow = Flow::Normal;
    if (seeking) {
      // Jumping to a label of the enclosing switch ([stmt.switch]/5): statements are passed
      // over until the label is reached, entering nested statements but not nested switches
      // ([stmt.switch]/4).
      auto afterBody = [&](u32 cnd, u32 it, u32 body, Flow f) {
        if (seeking) { flow = Flow::Normal; return true; }
        if (f == Flow::Break) { flow = Flow::Normal; return true; }
        if (f == Flow::Return) { flow = Flow::Return; return true; }
        if (it != NONE && !full([&] { return evalDiscard(it, Val(), Val()); })) return false;
        return loop(cnd, it, body, true, flow, ret);
      };
      switch (s.kind) {
        case TS::CaseL:
          if (!seekDefault && seekVal == s.val) seeking = false;
          return exec(s.s1, flow, ret);
        case TS::DefaultL:
          if (seekDefault) seeking = false;
          return exec(s.s1, flow, ret);
        case TS::Block: return execBlock(s.listFrom, s.listN, flow, ret);
        case TS::Decl: case TS::Group: break;   // handled below, as when not jumping
        case TS::If: {
          if (!exec(s.s1, flow, ret)) return false;
          if (!seeking || s.s2 == NONE) return true;
          return exec(s.s2, flow, ret);
        }
        case TS::While: case TS::Do: {
          Flow f;
          if (!exec(s.s1, f, ret)) return false;
          // S79: a label in the substatement of a statement whose condition declares a variable, which [stmt.dcl]/2 makes
          // unreachable by a jump from outside it (semantic analysis rejects it)
          if (!seeking && s.dN) return internal("a jump into a statement whose condition declares a variable ([stmt.dcl]/2)");
          return afterBody(s.e, NONE, s.s1, f);
        }
        case TS::For: {
          Flow f;
          if (!exec(s.s3, f, ret)) return false;
          if (!seeking && s.dN) return internal("a jump into a statement whose condition declares a variable ([stmt.dcl]/2)");
          return afterBody(s.e, s.e2, s.s3, f);
        }
        default: return true;
      }
    }
    switch (s.kind) {
      case TS::Nop: return true;
      case TS::StaticInit: {
        if (!tick()) return false;
        // [expr.const.core]/2: "a control flow that passes through a declaration of a block variable with static or
        // thread storage duration, unless that variable is usable in constant expressions", in the constant mode, where
        // such a variable is an object whose lifetime did not begin within the evaluation (S52)
        if (cq) return s.obj.var.v != NONE && cq->notUsable(s.obj.var) ? notConst(NotConst::StaticVar) : true;
        u32 gi = NONE;
        for (u32 i = 0; i < prog.globals.n && gi == NONE; i++)
          if (prog.globals[i].obj == s.obj) gi = i;
        if (gi == NONE || gi >= globals.n) return internal("a block variable with static storage duration without its object");
        // [basic.start.term]/5: control passes through the definition of a block variable destroyed
        if (staticPhase[gi] == 3)
          return ub("[basic.start.term]/5", "control passes through the definition of a block variable with static storage duration that has been destroyed");
        // [stmt.dcl]/3: initialized the first time control passes through its declaration, once
        if (staticPhase[gi] == 2) return true;
        if (staticPhase[gi] == 1)
          return ub("[stmt.dcl]/3", "control re-enters the declaration of a block variable with static storage duration recursively while it is being initialized");
        staticPhase[gi] = 1;
        const TGlobal& g = prog.globals[gi];
        // its dynamic initialization, in the context of its declaration ([basic.start.static]/2: a
        // constant-initialized one was initialized at the program's start)
        // [class.temporary]/6: the temporaries its initialization extends (S44: its reference members'), recorded with
        // it and destroyed just after it at termination ([class.temporary]/11, [basic.start.term]/4)
        u32 mark = extended.n;
        if (!g.constant && !full([&] { return initList(Loc{globals[gi].alloc, {}, 0}, g.initFrom, g.initN, true); })) {
          // the temporaries it extended are destroyed, the variable not being constructed ([except.ctor]/2)
          if (unwinds(callDepth)) cleanup([&] { return destroyAll(extended.p + mark, extended.n - mark); });
          extended.n = mark;
          if (unwinds(callDepth)) {
            // [stmt.dcl]/3: an initialization that exits via an exception is not complete, and is tried
            // again the next time control enters the declaration: the object has not begun its
            // construction (MODEL.md 9.1)
            staticPhase[gi] = 0;
            if (g.unconstructed != NONE) setStates(Loc{globals[gi].alloc, {}, 0}, prog.exprs[g.unconstructed]);
          }
          return false;
        }
        for (u32 k = mark; k < extended.n; k++) extendedBy.push(Owned{gi, extended[k]});
        extended.n = mark;
        if (!g.constant) markConst(g.obj, globals[gi].alloc);
        // [I] constructed, for the order of destruction ([basic.start.term]/4), when its initialization
        // completes, a constant-initialized one as if dynamically initialized
        staticPhase[gi] = 2;
        constructed.push(gi);
        // S59: first initialized during the destruction of the objects with static storage duration (before, a limit of the
        // machine): constructed then, destroyed by the termination pass's worklist, its constant destruction and its
        // temporaries' decided now (termDecide in Machine.lean; MODEL.md 9.2's S59 [I])
        if (terminating && termQ) return termConsiderAll(gi);
        return true;
      }
      case TS::CaseL: case TS::DefaultL: return exec(s.s1, flow, ret);   // [stmt.switch]/6
      case TS::Switch: {
        u64 v;
        if (!tick() || !full([&] { return evalInt(s.e, Val(), Val(), v); })) return false;
        // [stmt.switch]/5
        bool match = false;
        for (u32 i = 0; i < s.listN && !match; i++) match = prog.caseVals[s.listFrom + i] == v;
        if (!match && !s.flag) return true;
        seeking = true;
        seekDefault = !match;
        seekVal = v;
        Flow f;
        bool good = exec(s.s1, f, ret);
        seeking = false;
        if (!good) return false;
        flow = f == Flow::Break ? Flow::Normal : f;
        return true;
      }
      case TS::Expr: return tick() && full([&] { return evalDiscard(s.e, Val(), Val()); });
      case TS::Decl: case TS::Group: {
        u32 one = id;
        u32 savedLocals = locals.n;
        Vec<u32> made;
        bool good = execSeq(&one, 1, made, flow, ret);
        if (!good && unwinds(callDepth)) good = cleanup([&] { return destroyAll(made.p, made.n); });
        for (u32 i = 0; i < made.n; i++) killAlloc(made[i]);
        free(made.p);
        locals.n = savedLocals;
        return good;
      }
      case TS::Block: return execBlock(s.listFrom, s.listN, flow, ret);
      case TS::If: {
        u64 c;
        if (!tick() || !full([&] { return evalInt(s.e, Val(), Val(), c); })) return false;
        if (c != 0) return exec(s.s1, flow, ret);
        if (s.s2 != NONE) return exec(s.s2, flow, ret);
        return true;
      }
      case TS::While:
        // S79: a condition-declaration, in a scope of each iteration
        if (s.dN) return loopDecl(s.dFrom, s.dN, s.e, NONE, s.s1, flow, ret);
        return loop(s.e, NONE, s.s1, true, flow, ret);
      case TS::Do: return loop(s.e, NONE, s.s1, false, flow, ret);
      case TS::For: {
        if (s.s1 == NONE) return s.dN ? loopDecl(s.dFrom, s.dN, s.e, s.e2, s.s3, flow, ret) : loop(s.e, s.e2, s.s3, true, flow, ret);
        // the declaration's scope is the whole loop ([stmt.for])
        u32 savedLocals = locals.n;
        Vec<u32> made;
        u32 init = s.s1;
        bool good = execSeq(&init, 1, made, flow, ret);
        if (good && flow == Flow::Normal)
          good = s.dN ? loopDecl(s.dFrom, s.dN, s.e, s.e2, s.s3, flow, ret) : loop(s.e, s.e2, s.s3, true, flow, ret);
        if (good) good = destroyAll(made.p, made.n);
        else if (unwinds(callDepth)) good = cleanup([&] { return destroyAll(made.p, made.n); });
        free(made.p);
        locals.n = savedLocals;
        return good;
      }
      case TS::Return:
        flow = Flow::Return;
        ret = Val();
        if (s.e == NONE) return true;
        // [stmt.return]/2: the operand initializes the result object of the call
        if (hasResult) {
          Loc l = resultLoc;
          return full([&] { return evalInto(s.e, l); });
        }
        return full([&] { return evalR(s.e, Val(), Val(), ret); });
      case TS::Break: flow = Flow::Break; return true;
      case TS::Continue: flow = Flow::Continue; return true;
      case TS::Try: {
        // [except.throw]/2: the try block is the nearest while control is in its compound-statement
        u32 g = guards.n;
        guards.push(Guard{GK::Try, id, 0, false});
        bool good = execBlock(s.listFrom, s.listN, flow, ret);
        guards.n = g;
        if (good || stopped || !exc.active || exc.guard != g) return good;
        // [except.handle]/4: its first handler that matches
        u32 k;
        except::Conv conv;
        u32 a = exc.alloc;
        if (!select(id, allocs[a].ty, k, conv)) return internal("a try block that the search found without a handler that matches");
        exc = Exc{};
        return handle(a, conv, prog.handlers[s.hFrom + k], flow, ret);
      }
    }
    return internal("bad statement");
  }

  // The handler `h` gets control for the exception object at `a`, which it matches by `conv`
  // ([except.handle]/3; handle in Machine.lean): its variable, a block variable of its scope, is
  // initialized from the exception object ([except.handle]/15) by the exception handling mechanism
  // ([except.throw]/9); the handler is then active and the exception the currently handled one (/9, /10)
  // until the handler exits, when its variable is destroyed after the objects of its compound-statement,
  // and then, unless the handler exits by rethrowing and while no other active handler is for it, the
  // exception object ([except.throw]/4).
  bool handle(u32 a, const except::Conv& conv, const THandler& h, Flow& flow, Val& ret) {
    u32 savedLocals = locals.n;
    Vec<u32> made;
    bool good = true;
    if (h.hasVar) {
      u32 v = alloc(h.varTy, false);
      allocs[v].pad = repr::Pad::Err;   // S81: a handler's variable, automatic storage duration ([basic.indet]/1)
      locals.push(Bind{h.var, v});
      reads.n = 0;
      writes.n = 0;
      u32 g = guards.n;
      guards.push(Guard{GK::Mechanism, NONE, callDepth, false});
      bool savedIn = inCaught;
      u32 savedA = caughtAlloc;
      except::Conv savedConv = caughtConv;
      inCaught = true;
      caughtAlloc = a;
      caughtConv = conv;
      u32 tmp = NONE;
      if (h.hasTemp && !except::direct(conv)) {
        // [dcl.init.ref]/5: a temporary holding the converted value, which the reference binds to
        tmp = alloc(h.tempTy, false);
        Val cv;
        good = caughtValue(h.tempTy, cv) && storeVal(Loc{tmp, {}, 0}, cv);
        if (good) markConst(h.temp, tmp);
        good = good && storeVal(Loc{v, {}, 0}, ptrVal(addrOf(Loc{tmp, {}, 0})));
      } else {
        good = full([&] { return initList(Loc{v, {}, 0}, h.initFrom, h.initN, true); });
        // [dcl.type.cv]/4: a handler's const variable is a const object
        if (good) markConst(h.var, v);
      }
      inCaught = savedIn;
      caughtAlloc = savedA;
      caughtConv = savedConv;
      guards.n = g;
      good = terminateAt(g, good);
      if (!good) {
        locals.n = savedLocals;
        free(made.p);
        return false;
      }
      if (tmp != NONE) {
        locals.push(Bind{h.temp, tmp});
        made.push(tmp);
      }
      made.push(v);
    }
    // [except.handle]/9: the handler is active
    caughtObjs.push(a);
    good = execBlock(h.bodyFrom, h.bodyN, flow, ret);
    // /15: the variable's lifetime ends when the handler exits, after the objects of the handler
    bool exits = good || unwinds(callDepth);
    bool rethrown = !good && !stopped && exc.active && exc.alloc == a;
    if (exits) {
      Exc saved = exc;
      exc = Exc{};
      // (the variable first, then the temporary it binds: `made` is in the order of construction)
      bool ok = destroyAll(made.p, made.n);
      if (!ok) {
        free(made.p);
        locals.n = savedLocals;
        return false;
      }
      exc = saved;
    }
    for (u32 i = caughtObjs.n; i > 0; i--)
      if (caughtObjs[i - 1] == a) {
        for (u32 j = i - 1; j + 1 < caughtObjs.n; j++) caughtObjs[j] = caughtObjs[j + 1];
        caughtObjs.n--;
        break;
      }
    // [except.throw]/4: a point of potential destruction of the exception object, unless the handler exits
    // by rethrowing; the last of them destroys it
    bool other = false;
    for (u32 i = 0; i < caughtObjs.n; i++) other |= caughtObjs[i] == a;
    if (exits && !rethrown && !other) {
      Exc saved = exc;
      exc = Exc{};
      // with the temporaries its reference members extended, just after it (S45, ownedBy)
      bool ok = destroyAll(&a, 1) && destroyOwned(a, true, callDepth);
      if (!ok) {
        free(made.p);
        locals.n = savedLocals;
        return false;
      }
      exc = saved;
    }
    free(made.p);
    locals.n = savedLocals;
    return good;
  }
  // The exception object's value converted by the match (TK::CaughtValue), for a temporary of type `ty`.
  // S72: with `carried` (TK::UCharValue), one of an unsigned ordinary character type read by readCarry ([basic.indet]/2)
  bool caughtValue(TypeId ty, Val& out, bool carried = false) {
    if (!inCaught) return internal("the exception object outside the initialization of a handler's variable");
    Val v;
    if (!(carried ? readCarry(Loc{caughtAlloc, {}, 0}, allocs[caughtAlloc].ty, v) : readAt(Loc{caughtAlloc, {}, 0}, allocs[caughtAlloc].ty, v))) return false;
    switch (caughtConv.kind) {
      case except::ConvKind::PtrBase: {
        Ptr q;
        if (!upcastPtr(caughtConv.cls, caughtConv.base->path, caughtConv.base->pathN, v.p, true, q)) return false;
        out = ptrVal(q);
        return true;
      }
      case except::ConvKind::Null:
        out = types[ty].kind == TyKind::MemPtr ? memPtrVal(Ptr()) : ptrVal(Ptr());
        return true;
      default:
        out = v;
        return true;
    }
  }

  // Iteration, [stmt.while], [stmt.do], [stmt.for]. `test` says whether the condition is
  // checked before the first body.
  // S79: loopDecl in Machine.lean ([stmt.while]/2, [stmt.for]/1): iteration whose condition declares a variable: each iteration a
  // scope of its own, in which the declaration's statements create the decision variable before the condition is evaluated, the
  // substatement and the expression are executed, and which ends, destroying it, after them, when the condition yields false, and on
  // `break`, `return` and an exception leaving it.
  bool loopDecl(u32 dFrom, u32 dN, u32 cnd, u32 it, u32 body, Flow& flow, Val& ret) {
    for (;;) {
      if (!tick()) return false;
      u32 savedLocals = locals.n;
      Vec<u32> made;
      Flow f0;
      bool good = execSeq(prog.lists.p + dFrom, dN, made, f0, ret);
      bool exit = false;
      if (good) {
        u64 c;
        good = full([&] { return evalInt(cnd, Val(), Val(), c); });
        if (good && c == 0) {
          flow = Flow::Normal;
          exit = true;
        } else if (good) {
          Flow f;
          good = exec(body, f, ret);
          if (good && f == Flow::Break) {
            flow = Flow::Normal;
            exit = true;
          } else if (good && f == Flow::Return) {
            flow = Flow::Return;
            exit = true;
          } else if (good && it != NONE) {
            good = full([&] { return evalDiscard(it, Val(), Val()); });
          }
        }
      }
      if (good) good = destroyAll(made.p, made.n);
      else if (unwinds(callDepth)) good = cleanup([&] { return destroyAll(made.p, made.n); });
      free(made.p);
      locals.n = savedLocals;
      if (!good) return false;
      if (exit) return true;
    }
  }
  bool loop(u32 cnd, u32 it, u32 body, bool test, Flow& flow, Val& ret) {
    for (;;) {
      if (!tick()) return false;
      if (test && cnd != NONE) {
        u64 c;
        if (!full([&] { return evalInt(cnd, Val(), Val(), c); })) return false;
        if (c == 0) { flow = Flow::Normal; return true; }
      }
      test = true;
      Flow f;
      if (!exec(body, f, ret)) return false;
      if (f == Flow::Break) { flow = Flow::Normal; return true; }
      if (f == Flow::Return) { flow = Flow::Return; return true; }
      if (it != NONE && !full([&] { return evalDiscard(it, Val(), Val()); })) return false;
    }
  }

  // [basic.start]: static storage is zero-initialized, then initialized, then main is called.
  // [basic.start.static]/2: zero-initialization (the allocation) and constant initialization
  // strongly happen before any dynamic initialization; [basic.start.dynamic]/3: the ordered
  // dynamic initializations of one translation unit happen in the order of the definitions,
  // here all before `main` ([basic.start.dynamic]/5, implementation-defined).
  // termOutside in Machine.lean (S58): the outside object of `o`, the run-time allocation `x` of `rt`: outsideVar's where
  // constant evaluation knows its type; otherwise one not usable in constant expressions, of its run-time type, without
  // values.
  bool termOutside(const Machine& rt, const Obj& o, u32 x, u32& out) {
    TypeId ty = 0;
    bool usable = false, ok = true;
    const char* why = "";
    Vec<ConstQuery::Scalar> vals;
    Vec<u32> paths;
    bool known = cq->outside(o, ty, usable, vals, paths, ok, why);
    free(vals.p);
    free(paths.p);
    if (known) return outsideVar(o, true, out);
    for (u32 i = 0; i < outside.n; i++)
      if (outside[i].o == o) {
        out = outside[i].alloc;
        return true;
      }
    out = allocRaw(rt.allocs[x].ty, false);
    outside.push(Outside{o, out, false, true, false});
    return true;
  }
  // termTarget in Machine.lean (S58): the constant mode's allocation at termination for the run-time allocation `x` a
  // pointer value of the object copied (`self`, into `b`) points into: the copy; an object with static storage duration
  // by termOutside; a type_info object by constTypeInfo; a string literal object by constStr, one per run-time object
  // (`memo` in termCopy); any other allocation, whose storage has ended, an allocation of its type without values whose
  // storage has ended ([I], a pointer no evaluation may follow).
  bool termTarget(const Machine& rt, u32 self, u32 b, u32 x, u32& out) {
    if (x == self) {
      out = b;
      return true;
    }
    for (u32 i = rt.globals.n; i > 0; i--)
      if (rt.globals[i - 1].alloc == x) {
        const Obj& o = rt.globals[i - 1].obj;
        if (o.typeInfo != NONE) {
          if (o.typeInfo >= prog.typeInfos.n) return internal("a type_info object without its entry");
          Loc l;
          if (!constTypeInfo(prog.typeInfos[o.typeInfo], l)) return false;
          out = l.alloc;
          return true;
        }
        return termOutside(rt, o, x, out);
      }
    for (u32 i = rt.staticTemps.n; i > 0; i--)
      if (rt.staticTemps[i - 1].alloc == x) return termOutside(rt, rt.staticTemps[i - 1].obj, x, out);
    for (u32 i = rt.strings.n; i > 0; i--)
      if (rt.strings[i - 1].alloc == x) {
        out = constStr(rt.strings[i - 1].e, true);
        return true;
      }
    // S63: an object with dynamic storage duration still allocated at termination
    if (rt.allocs[x].dynamic && rt.allocs[x].live)
      return stop("not in the reference yet", "a pointer value into an object with dynamic storage duration in an object whose constant destruction is decided at termination");
    out = allocRaw(rt.allocs[x].ty, false);
    killAlloc(out);
    return true;
  }
  // leaked in Machine.lean (S63): [expr.const.core]/2's new-expression bullet at the end of an evaluation in the constant mode,
  // an object a non-placement new-expression created within it whose storage no delete-expression deallocated.
  bool leaked() const {
    for (u32 i = 0; i < allocs.n; i++)
      if (allocs[i].dynamic && allocs[i].live) return true;
    return false;
  }
  // termCopy in Machine.lean (S58): the object `o`, the run-time allocation `self` of `rt`, as an allocation created within
  // the evaluation, its name designating it (cres): its cells (each pointer value's allocation by termTarget, each
  // allocation once, in the order of the cells; a record of the dynamic type with its path), construction states and
  // const flag.
  bool termCopy(const Machine& rt, const Obj& o, u32 self, u32& b) {
    const Alloc al = rt.allocs[self];
    b = allocRaw(al.ty, false);
    cres = true;
    cresObj = o;
    cresStatic = true;
    cresAlloc = b;
    Vec<u32> from, to;
    bool good = true;
    for (u32 k = 0; k < al.cellN && good; k++) {
      const Cell& c = rt.cells[al.cellFrom + k];
      if (!c.init || c.v.kind != VK::Ptr || c.v.p.kind == PK::Null) continue;
      bool seen = false;
      for (u32 j = 0; j < from.n && !seen; j++) seen = from[j] == c.v.p.alloc;
      if (seen) continue;
      u32 y = 0;
      good = termTarget(rt, self, b, c.v.p.alloc, y);
      from.push(c.v.p.alloc);
      to.push(y);
    }
    for (u32 k = 0; k < al.cellN && good; k++) {
      Cell c = rt.cells[al.cellFrom + k];
      if (c.init && c.v.kind == VK::Ptr && c.v.p.kind != PK::Null)
        for (u32 j = 0; j < from.n; j++)
          if (from[j] == c.v.p.alloc) {
            c.v.p.alloc = to[j];
            break;
          }
      if (c.init && c.v.kind == VK::Dyn) {
        u32 f = dynPaths.n;
        for (u32 j = 0; j < c.v.objN; j++) dynPaths.push(rt.dynPaths[c.v.objFrom + j]);
        c.v.objFrom = f;
      }
      cells[allocs[b].cellFrom + k] = c;
    }
    free(from.p);
    free(to.p);
    if (!good) return false;
    // the construction states, the latest first as in `rt`
    Vec<u32> es;
    for (u32 i = al.states; i != NONE; i = rt.stateEntries[i].next) es.push(i);
    for (u32 k = es.n; k > 0; k--) {
      const StateEntry& e = rt.stateEntries[es[k - 1]];
      StateEntry n{allocs[b].states, statePaths.n, e.pathN, e.st};
      for (u32 j = 0; j < e.pathN; j++) statePaths.push(rt.statePaths[e.pathFrom + j]);
      stateEntries.push(n);
      allocs[b].states = stateEntries.n - 1;
    }
    free(es.p);
    // S61: the ends of lifetimes explicit calls gave its subobjects, the latest first as in `rt`
    Vec<u32> xs;
    for (u32 i = al.ended; i != NONE; i = rt.endedEntries[i].next) xs.push(i);
    for (u32 k = xs.n; k > 0; k--) {
      const StateEntry& e = rt.endedEntries[xs[k - 1]];
      StateEntry n{allocs[b].ended, statePaths.n, e.pathN, e.st};
      for (u32 j = 0; j < e.pathN; j++) statePaths.push(rt.statePaths[e.pathFrom + j]);
      endedEntries.push(n);
      allocs[b].ended = endedEntries.n - 1;
    }
    free(xs.p);
    // S62: and the places a placement new-expression left without an object
    Vec<u32> vs;
    for (u32 i = al.vacant; i != NONE; i = rt.endedEntries[i].next) vs.push(i);
    for (u32 k = vs.n; k > 0; k--) {
      const StateEntry& e = rt.endedEntries[vs[k - 1]];
      StateEntry n{allocs[b].vacant, statePaths.n, e.pathN, e.st};
      for (u32 j = 0; j < e.pathN; j++) statePaths.push(rt.statePaths[e.pathFrom + j]);
      endedEntries.push(n);
      allocs[b].vacant = endedEntries.n - 1;
    }
    free(vs.p);
    allocs[b].isConst = al.isConst;
    allocs[b].constNew = al.constNew;
    allocs[b].implicit = al.implicit;   // S68
    // S81: the padding state, where the machine knows it, the latest first as in `rt`
    allocs[b].pad = rt.padKnown(al) ? al.pad : repr::Pad::Opaque;
    // S82: its changed ranges only where the machine knows the state (termCopy in Machine.lean)
    if (rt.padKnown(al)) {
      Vec<u32> ps;
      for (u32 i = al.pads; i != NONE; i = rt.padEntries[i].next) ps.push(i);
      for (u32 k = ps.n; k > 0; k--) {
        const PadEntry& e = rt.padEntries[ps[k - 1]];
        setPads(b, e.lo, e.hi, e.p);
      }
      free(ps.p);
    }
    // S69: the ends by reuse, the latest first as in `rt`
    u32 rt2[2] = {al.reused, al.partly};
    u32* to2[2] = {&allocs[b].reused, &allocs[b].partly};
    for (u32 w = 0; w < 2; w++) {
      Vec<u32> ys;
      for (u32 i = rt2[w]; i != NONE; i = rt.endedEntries[i].next) ys.push(i);
      for (u32 k = ys.n; k > 0; k--) {
        const StateEntry& e = rt.endedEntries[ys[k - 1]];
        StateEntry n{*to2[w], statePaths.n, e.pathN, e.st};
        for (u32 j = 0; j < e.pathN; j++) statePaths.push(rt.statePaths[e.pathFrom + j]);
        endedEntries.push(n);
        *to2[w] = endedEntries.n - 1;
      }
      free(ys.p);
    }
    return true;
  }
  // constEvalDestroyCells in Machine.lean (S58): [expr.const.defns]/3's hypothetical destruction of the object `o`, the
  // allocation `a` of this machine at the start of termination, in the constant mode on a copy of its cells (termCopy), a
  // fresh machine with the query of the end of translation (ProgQuery); this machine's state unchanged.
  void termEval(const ProgQuery& q, const Obj& o, u32 a, ConstResult& out) const {
    Machine m(t, prog, types);
    m.cq = &q;
    m.stepLimit = 64ull * q.steps + 1000000;
    out = ConstResult{};
    u32 b = 0;
    bool ok = m.termCopy(*this, o, a, b);
    TypeId ty = allocs[a].ty;
    if (ok) ok = m.full([&] { return m.destroyObj(Loc{b, {}, 0}, ty); });
    if (m.stopped) {
      stopWhyOf(m, out);
      return;
    }
    if (!ok) {
      out.why = NotConst::Exception;
      return;
    }
    if (m.leaked()) {
      out.why = NotConst::NewStorage;
      return;
    }
    out.ok = true;
  }
  // destroysUser in Machine.lean (S58): destroying an object of the type invokes a function that is not constexpr
  // (Consts.userDtors at the end).
  bool destroysUser(TypeId ty) const {
    while (types[ty].kind == TyKind::Array) ty = types[ty].inner;
    if (types[ty].kind != TyKind::Class) return false;
    for (u32 i = 0; i < prog.endUserDtors.n; i++)
      if (prog.endUserDtors[i] == types[ty].cls) return true;
    return false;
  }
  // S58, S59: the query of the end of translation during termination (ProgQuery), and the allocations found to have constant
  // destruction outside Program.constDestruction (State.termFoundL in Machine.lean): at the start of termination, and those
  // whose construction completed during it, each when its initialization completed
  const ProgQuery* termQ = nullptr;
  Vec<u32> termFound;
  // destroyedLast in Machine.lean: Program.constDestruction's variables (S55) and the temporaries of constexpr references (S57)
  bool cdObj(const Obj& o) const {
    for (u32 i = 0; i < prog.constDestruction.n; i++)
      if (prog.constDestruction[i] == o) return true;
    return false;
  }
  bool cdTemp(u32 t) const {
    for (u32 i = 0; i < staticTemps.n; i++)
      if (staticTemps[i].alloc == t) return cdObj(staticTemps[i].obj);
    return false;
  }
  bool tempObj(u32 t, Obj& o) const {
    for (u32 i = staticTemps.n; i > 0; i--)
      if (staticTemps[i - 1].alloc == t) {
        o = staticTemps[i - 1].obj;
        return true;
      }
    return false;
  }
  // termCandidate and termDecide in Machine.lean: a candidate decided by [expr.const.defns]/3's hypothetical destruction on
  // a copy of its cells (termEval), found ones in termFound; a stop of it not in the reference yet
  bool termConsider(u32 a, const Obj& o) {
    if (!allocs[a].live || !needsDtor(allocs[a].ty) || destroysUser(allocs[a].ty)) return true;
    ConstResult r;
    termEval(*termQ, o, a, r);
    if (r.ok) {
      termFound.push(a);
      return true;
    }
    if (!notConstStops(r.why)) return true;
    char why[800], m[1000];
    if (r.why == NotConst::NotYet) snprintf(why, sizeof why, "its constant evaluation reaches %s, which is not in the reference yet", r.msg);
    else snprintf(why, sizeof why, "%s", notConstMessage(r.why));
    snprintf(m, sizeof m, "the constant destruction at termination of an object with static storage duration ([basic.start.term]/3, [expr.const.defns]/3): %s", why);
    return stop("not in the reference yet", m);
  }
  // the constructed object gi and the temporaries it extends, the last created first
  bool termConsiderAll(u32 gi) {
    if (!cdObj(prog.globals[gi].obj) && !termConsider(globals[gi].alloc, prog.globals[gi].obj)) return false;
    for (u32 j = extendedBy.n; j > 0; j--) {
      if (extendedBy[j - 1].gi != gi) continue;
      u32 t = extendedBy[j - 1].alloc;
      Obj o;
      if (!cdTemp(t) && tempObj(t, o) && !termConsider(t, o)) return false;
    }
    return true;
  }
  bool termIsFound(u32 a) const {
    for (u32 i = 0; i < termFound.n; i++)
      if (termFound[i] == a) return true;
    return false;
  }
  // termUsable in Machine.lean: a variable by Env.notUsable, a temporary as ConstQuery::outside says
  bool termUsable(const Obj& o) const {
    if (o.var.v != NONE) return !termQ->notUsable(o.var);
    TypeId ty = 0;
    bool u = false, ok = true;
    const char* why = "";
    Vec<ConstQuery::Scalar> vals;
    Vec<u32> paths;
    bool known = termQ->outside(o, ty, u, vals, paths, ok, why);
    free(vals.p);
    free(paths.p);
    return known && u;
  }
  // termGroup in Machine.lean
  u32 termGroup(u32 a, bool last, bool hasObj, const Obj& o) const {
    if (last) return 2;
    if (!termIsFound(a)) return 0;
    return hasObj && termUsable(o) ? 2 : 1;
  }
  // an entry of the termination pass's worklist (termPass): a variable's allocation (gi) or a temporary it extends
  struct TItem {
    u32 alloc, gi;
    bool temp;
    u32 group;
  };
  // the constructed objects from the (from+1)-th on, newest first, each variable before the temporaries it extends (the last
  // created first), of the group `pass` (NONE: every group)
  void termItems(u32 from, Vec<TItem>& out, u32 pass) const {
    for (u32 k = constructed.n; k > from; k--) {
      u32 gi = constructed[k - 1];
      u32 g = termGroup(globals[gi].alloc, cdObj(prog.globals[gi].obj), true, prog.globals[gi].obj);
      if (pass == NONE || g == pass) out.push(TItem{globals[gi].alloc, gi, false, g});
      for (u32 j = extendedBy.n; j > 0; j--) {
        if (extendedBy[j - 1].gi != gi) continue;
        u32 t = extendedBy[j - 1].alloc;
        Obj o;
        bool has = tempObj(t, o);
        u32 gt = termGroup(t, cdTemp(t), has, o);
        if (pass == NONE || gt == pass) out.push(TItem{t, gi, true, gt});
      }
    }
  }
  bool runProgram(u64& exitValue) {
    for (u32 i = 0; i < prog.globals.n; i++) {
      const TGlobal& g = prog.globals[i];
      globals.push(Bind{g.obj, alloc(g.ty, true)});
      // S81: static storage duration, zero-initialized, its padding bits too ([basic.start.static]/2, [dcl.init.general]/5)
      allocs[globals[globals.n - 1].alloc].pad = repr::Pad::Zero;
      // MODEL.md 9.1: outside its lifetime until its dynamic initialization ([basic.life]/7, its note)
      if (g.unconstructed != NONE && !setStates(Loc{globals[globals.n - 1].alloc, {}, 0}, prog.exprs[g.unconstructed])) return false;
      staticPhase.push(0);
    }
    // [stmt.dcl]/3: a block variable's dynamic initialization is not one of these; [basic.start.term]/4:
    // the others are constructed in the order of their definitions, a statically initialized one as if
    // dynamically initialized
    for (int phase = 0; phase < 2; phase++)
      for (u32 i = 0; i < prog.globals.n; i++) {
        const TGlobal& g = prog.globals[i];
        if (g.constant == (phase == 0) && !(phase == 1 && g.block)) {
          // [basic.start.dynamic]/8: a dynamic initialization that exits via an exception invokes
          // std::terminate
          u32 gd = guards.n;
          if (phase == 1) guards.push(Guard{GK::Init, NONE, 0, false});
          // [class.temporary]/6: the temporaries its initialization extends, recorded with it
          u32 mark = extended.n;
          // [expr.const.core]/9: the constant initializations' values are constant expressions' (constPhase)
          constPhase = phase == 0;
          bool good = full([&] { return initList(Loc{globals[i].alloc, {}, 0}, g.initFrom, g.initN, true); });
          constPhase = false;
          for (u32 k = mark; k < extended.n; k++) extendedBy.push(Owned{i, extended[k]});
          extended.n = mark;
          if (phase == 1) {
            guards.n = gd;
            good = terminateAt(gd, good);
          }
          if (!good) return false;
          markConst(g.obj, globals[i].alloc);
        }
        // a type_info object is never destroyed ([expr.typeid]/1: unspecified, as the Itanium C++ ABI's)
        if (phase == 1 && !g.block && g.obj.typeInfo == NONE) constructed.push(i);
      }
    Vec<u32> none;
    Val r;
    const TFun* f = defn(prog.main);
    if (!f) return internal("no main");
    if (!call(f, none, Val(), nullptr, r)) {
      // the stack unwound when no handler is found ([except.handle]/8, the policy)
      if (!stopped && exc.active && exc.term) return terminate(exc.term);
      if (!stopped && exc.active) return internal("an exception for a handler that left the program");
      return false;
    }
    // [basic.start.term]/1, /4: returning from main destroys the constructed objects with static storage
    // duration, in the reverse order of their deemed construction; [stmt.dcl]/4: a block variable only
    // if it was constructed
    terminating = true;
    // [basic.start.term]/3: an object with constant destruction after every other one (S55: those whose destruction
    // invokes a user-provided constexpr destructor, Program.constDestruction; S57: the temporaries of constexpr references
    // among them); S58: the others whose destruction is not trivial and invokes no function that is not constexpr
    // (termCandidates in Machine.lean), each found to have constant destruction or not at the start of termination by
    // [expr.const.defns]/3's hypothetical destruction on a copy of its cells (termEval), a stop of it not in the reference
    // yet; the order of termOrder: those without constant destruction in /4's order, then those found to have it not usable
    // in constant expressions, then the usable ones with Program.constDestruction's, each group in the reverse order of
    // deemed construction
    ProgQuery q(prog);
    termQ = &q;
    for (u32 k = constructed.n; k > 0; k--)
      if (!termConsiderAll(constructed[k - 1])) return false;
    // S59: a worklist (termPass in Machine.lean): an object first constructed during termination (a block variable with
    // static storage duration, [stmt.dcl]/3; before, a limit of the machine), its constant destruction decided when its
    // initialization completes (termConsiderAll in StaticInit), destroyed after the destruction in progress and before every
    // object whose destruction has not begun, by groups (termMerge; MODEL.md 14's S59 [I])
    Vec<TItem> items;
    for (u32 pass = 0; pass < 3; pass++) termItems(0, items, pass);
    for (u32 i = 0; i < items.n; i++) {
      TItem it = items[i];
      if (!it.temp && prog.globals[it.gi].block) staticPhase[it.gi] = 3;
      u32 n0 = constructed.n;
      if (allocs[it.alloc].live && needsDtor(allocs[it.alloc].ty) && !destroyObj(Loc{it.alloc, {}, 0}, allocs[it.alloc].ty)) {
        free(items.p);
        return false;
      }
      // S61: a trivial destructor invoked for an object an explicit destructor call destroyed (MODEL.md 9.1 [I])
      if (allocs[it.alloc].live && !needsDtor(allocs[it.alloc].ty) && !checkDestroyEnded(Loc{it.alloc, {}, 0})) {
        free(items.p);
        return false;
      }
      if (constructed.n == n0) continue;
      // termMerge: the objects constructed during it, newest first, each before the rest of its group and of the later ones
      Vec<TItem> fresh, merged;
      termItems(n0, fresh, NONE);
      for (u32 j = 0; j <= i; j++) merged.push(items[j]);
      for (u32 g = 0; g < 3; g++) {
        for (u32 j = 0; j < fresh.n; j++)
          if (fresh[j].group == g) merged.push(fresh[j]);
        for (u32 j = i + 1; j < items.n; j++)
          if (items[j].group == g) merged.push(items[j]);
      }
      free(fresh.p);
      free(items.p);
      items = merged;
    }
    free(items.p);
    termQ = nullptr;
    for (u32 i = 0; i < globals.n; i++) killAlloc(globals[i].alloc);
    if (r.kind != VK::Int) return internal("main did not return an int");
    exitValue = r.i;
    return true;
  }
};

}  // namespace

// constEvalCall in Const.lean (S52, DESIGN.md component 7, MODEL.md 9.2): `e` evaluated as a core constant expression in
// the machine's constant mode, at the point the query describes: a fresh machine (no output, no program start,
// constPhase unset) over the program's snapshot, the objects whose lifetime did not begin within the evaluation made on
// demand (outsideVar), the open orders lexical ([intro.execution]/16); its value at the boundary (resultVal), or the rule
// it meets (stopWhy). The machine's own step limit is a multiple of the policy's count of full-expressions, so that the
// policy decides.
void constEvalCall(const Target& t, const Program& prog, Types& types, const ConstQuery& q, u32 e, ConstResult& out) {
  Machine m(t, prog, types);
  m.cq = &q;
  m.stepLimit = 64ull * q.steps + 1000000;
  Val v;
  bool ok = m.full([&] { return m.evalR(e, Val(), Val(), v); });
  out = ConstResult{};
  auto notYet = [&](const char* fmt, const char* a) {
    out.why = NotConst::NotYet;
    snprintf(out.msg, sizeof out.msg, fmt, a);
  };
  // stopWhy in Const.lean: the rule of [expr.const.core]/2 a stop names: an operation with undefined or erroneous
  // behavior (its message the rule), a comparison whose result is unspecified, the check of a bullet; the machine's own
  // limits and internal stops are not in the reference yet, never ill-formed
  if (m.stopped) {
    const char* msg = m.stopMsg;
    auto after = [&](const char* k) { return msg + strlen(k) + 2; };
    if (strncmp(msg, "notconst:", 9) == 0) {
      out.why = m.cwhy;
      snprintf(out.msg, sizeof out.msg, "%s", m.cmsg);
    } else if (strncmp(msg, "undefined:", 10) == 0 || strncmp(msg, "erroneous:", 10) == 0) {
      out.why = NotConst::Operation;
      snprintf(out.msg, sizeof out.msg, "%s", after("undefined"));
    } else if (strncmp(msg, "unspecified:", 12) == 0) {
      out.why = NotConst::Unspecified;
    } else if (strncmp(msg, "limit:", 6) == 0) {
      notYet("a limit of the abstract machine (%s)", after("limit"));
    } else if (strncmp(msg, "internal:", 9) == 0) {
      notYet("an internal stop of the abstract machine (%s)", after("internal"));
    } else if (strncmp(msg, "terminate:", 10) == 0) {
      out.why = NotConst::Exception;
    } else if (strncmp(msg, "not in the reference yet:", 25) == 0) {
      notYet("%s", after("not in the reference yet"));
    } else {
      notYet("an internal stop of the abstract machine (%s)", msg);
    }
    return;
  }
  if (!ok) {
    out.why = NotConst::Exception;
    return;
  }
  if (m.leaked()) {
    out.why = NotConst::NewStorage;
    return;
  }
  // resultVal in Const.lean: an integer, bool, enumeration or floating-point value (VK::Int, its value or encoding, as
  // constEval gives them); S53: a pointer value by resultPtr, a pointer to member value as it is; an object of class type
  // is not in the reference yet (slice 3)
  switch (v.kind) {
    case VK::Int:
      out.ok = true;
      out.v = v.i;
      out.c.k = ConstScalar::K::Int;
      out.c.v = v.i;
      return;
    case VK::Ptr: m.resultPtr(v.p, out); return;
    // S92: a pointer to a function, a permitted result ([expr.const.const]/2)
    case VK::Fn:
      out.ok = true;
      out.c.k = ConstScalar::K::Ptr;
      out.c.null = false;
      out.c.fn = v.fn;
      return;
    case VK::MemPtr: {
      out.ok = true;
      out.c.k = ConstScalar::K::MemPtr;
      memptr::MemPtrV mp;
      out.c.mpNull = !Machine::memPtrOf(v.p, mp);
      if (!out.c.mpNull) {
        out.c.mpCls = mp.cls;
        out.c.upN = mp.upN;
        out.c.downN = mp.downN;
        out.c.memberN = mp.memberN;
        for (u32 i = 0; i < mp.n() && i < kMaxPath; i++) out.c.mpSteps[i] = mp.steps[i];
      }
      return;
    }
    case VK::Obj: notYet("%s", "a result of class type (slice 3 of the constant evaluation of calls, CLAUDE.md \"Next\")"); return;
    // S72: an indeterminate or erroneous value of an unsigned ordinary character type carried to the result
    // ([expr.const.const]/4: a constituent value that "is indeterminate or erroneous")
    case VK::Unset: out.why = NotConst::ErroneousResult; return;
    default: notYet("%s", "a result that is not a value"); return;
  }
}

namespace {
// stopWhy in Const.lean for a machine that stopped (S52; shared by constEvalCall, constEvalObj and constEvalDestroy, S55).
void stopWhyOf(const Machine& m, ConstResult& out) {
  auto notYet = [&](const char* fmt, const char* a) {
    out.why = NotConst::NotYet;
    snprintf(out.msg, sizeof out.msg, fmt, a);
  };
  const char* msg = m.stopMsg;
  auto after = [&](const char* k) { return msg + strlen(k) + 2; };
  if (strncmp(msg, "notconst:", 9) == 0) {
    out.why = m.cwhy;
    snprintf(out.msg, sizeof out.msg, "%s", m.cmsg);
  } else if (strncmp(msg, "undefined:", 10) == 0 || strncmp(msg, "erroneous:", 10) == 0) {
    out.why = NotConst::Operation;
    snprintf(out.msg, sizeof out.msg, "%s", after("undefined"));
  } else if (strncmp(msg, "unspecified:", 12) == 0) {
    out.why = NotConst::Unspecified;
  } else if (strncmp(msg, "limit:", 6) == 0) {
    notYet("a limit of the abstract machine (%s)", after("limit"));
  } else if (strncmp(msg, "internal:", 9) == 0) {
    notYet("an internal stop of the abstract machine (%s)", after("internal"));
  } else if (strncmp(msg, "terminate:", 10) == 0) {
    out.why = NotConst::Exception;
  } else if (strncmp(msg, "not in the reference yet:", 25) == 0) {
    notYet("%s", after("not in the reference yet"));
  } else {
    notYet("an internal stop of the abstract machine (%s)", msg);
  }
}
// resultVal in Const.lean for a scalar (S52, S53; S55's resultValIn through resultPtr's check of the result object).
void scalarOut(Machine& m, const Val& v, ConstResult& out) {
  switch (v.kind) {
    case VK::Int:
      out.ok = true;
      out.v = v.i;
      out.c.k = ConstScalar::K::Int;
      out.c.v = v.i;
      return;
    case VK::Ptr: m.resultPtr(v.p, out); return;
    // S92: a pointer to a function, a permitted result ([expr.const.const]/2)
    case VK::Fn:
      out.ok = true;
      out.c.k = ConstScalar::K::Ptr;
      out.c.null = false;
      out.c.fn = v.fn;
      return;
    case VK::MemPtr: {
      out.ok = true;
      out.c.k = ConstScalar::K::MemPtr;
      memptr::MemPtrV mp;
      out.c.mpNull = !Machine::memPtrOf(v.p, mp);
      if (!out.c.mpNull) {
        out.c.mpCls = mp.cls;
        out.c.upN = mp.upN;
        out.c.downN = mp.downN;
        out.c.memberN = mp.memberN;
        for (u32 i = 0; i < mp.n() && i < kMaxPath; i++) out.c.mpSteps[i] = mp.steps[i];
      }
      return;
    }
    // S72: as resultVal (an indeterminate or erroneous constituent value, [expr.const.const]/4)
    case VK::Unset: out.why = NotConst::ErroneousResult; return;
    default:
      out.why = NotConst::NotYet;
      snprintf(out.msg, sizeof out.msg, "%s", "a result that is not a value");
      return;
  }
}
// objVals in Const.lean (S55): the constituent values of the object of type `ty` whose cells start at `off` in the
// allocation `a` ([intro.object]/12), each with its path below `path` (`pn` steps), appended to `vals` (paths in `paths`);
// false with the rule otherwise: a scalar without a value ErroneousResult ([expr.const.const]/4). S57: each union with the
// record of its active member at its own path (~0 for none), a union without an active member having no other.
// S56: an object of a dynamic class too, its records of the dynamic type no constituent values, the places of virtual base
// classes among the bases holding no subobject, a most derived object's (`nv` false) virtual base class subobjects after its
// members by their indices.
bool objVals(Machine& m, u32 a, TypeId ty, u32 off, u32* path, u32 pn, Vec<ConstObjVal>& vals, Vec<u32>& paths,
             ConstResult& out, u32 fuel, bool nv = false) {
  auto notYet = [&](const char* msg) {
    out.why = NotConst::NotYet;
    snprintf(out.msg, sizeof out.msg, "%s", msg);
    return false;
  };
  if (fuel == 0 || pn >= kMaxPath) return notYet("an object nested too deeply for the constant mode's boundary");
  const Type& t = m.types[ty];
  if (t.kind == TyKind::Array) {
    u32 n = m.L.cellCount(m.types, t.inner);
    for (u32 i = 0; i < t.bound; i++) {
      path[pn] = i;
      if (!objVals(m, a, t.inner, off + i * n, path, pn + 1, vals, paths, out, fuel - 1)) return false;
    }
    return true;
  }
  const Cell& c0 = m.cells[m.allocs[a].cellFrom + off];
  if (t.kind == TyKind::Class) {
    const ClassLayout* c = m.L.cls(t.cls);
    if (!c) return notYet("an object of a class without a layout at the constant mode's boundary");
    if (c->isUnion) {
      // S57: the record of its active member at its own path first (CVal.unionRec, ~0 for none), then the member's
      // constituent values; a union without an active member has none ([intro.object]/12; before, not in the reference yet)
      ConstScalar rec;
      bool active = c0.init && c0.v.kind == VK::Int;
      rec.v = active ? c0.v.i : ~0ull;
      vals.push(ConstObjVal{paths.n, pn, rec});
      for (u32 j = 0; j < pn; j++) paths.push(path[j]);
      if (!active) return true;
      u32 k = static_cast<u32>(c0.v.i);
      if (k >= c->membersN) return notYet("a union whose record of its active member names no member");
      path[pn] = k;
      return objVals(m, a, m.L.member(*c, k), off + m.cellIndex(m.types.classT(t.cls), &k, 1), path, pn + 1, vals, paths,
                     out, fuel - 1);
    }
    for (u32 k = 0; k < c->membersN; k++) {
      if (c->isVirtualSlot(k)) continue;
      path[pn] = k;
      if (!objVals(m, a, m.L.member(*c, k), off + m.cellIndex(m.types.classT(t.cls), &k, 1), path, pn + 1, vals, paths,
                   out, fuel - 1, k < c->nbases))
        return false;
    }
    for (u32 j = 0; !nv && j < c->vbasesN; j++) {
      u32 k = c->membersN + j;
      path[pn] = k;
      if (!objVals(m, a, m.types.classT(m.L.vbase(*c, j)), off + m.cellIndex(m.types.classT(t.cls), &k, 1), path, pn + 1,
                   vals, paths, out, fuel - 1, true))
        return false;
    }
    return true;
  }
  if (!c0.init) {
    out.why = NotConst::ErroneousResult;
    return false;
  }
  ConstResult r;
  scalarOut(m, c0.v, r);
  if (!r.ok) {
    out = r;
    return false;
  }
  vals.push(ConstObjVal{paths.n, pn, r.c});
  for (u32 j = 0; j < pn; j++) paths.push(path[j]);
  return true;
}
}  // namespace

// constEvalObj in Const.lean (S55, DESIGN.md component 7's S55 [D]): the initialization of the subobject at `path`, of
// class type, of an object of type `ty` by the class prvalue `e`, evaluated as a core constant expression in the
// machine's constant mode: the object an allocation created within the evaluation, the result object of `obj` if given
// (State.cresult), the subobject's construction not begun when a constructor initializes it (TExpr.byCtor), one
// full-expression; its constituent values by their paths from the subobject, or the rule it meets; S85: its storage begun
// with the padding state the object's storage has at run time (resultPad), and the padding states the initialization gave
// the subobject's bytes (foldedPads).
void constEvalObj(const Target& t, const Program& prog, Types& types, const ConstQuery& q, const Obj* obj, bool isStatic,
                  TypeId ty, const u32* path, u32 pathN, u32 e, ConstResult& out, Vec<ConstObjVal>& vals, Vec<u32>& paths,
                  bool& padsKnown, Vec<PadRange>& pads) {
  Machine m(t, prog, types);
  m.cq = &q;
  m.stepLimit = 64ull * q.steps + 1000000;
  out = ConstResult{};
  u32 a = m.alloc(ty, false);
  // S85 (resultPad): the padding state of its storage at run time: zero for a variable with static storage duration
  // ([basic.start.static]/2, MODEL.md 9.1's S81 [I]), erroneous for one with automatic storage duration ([basic.indet]/1),
  // not known for a temporary a reference extends (CWG1634) and without an object
  m.allocs[a].pad = obj && obj->var.v != NONE ? (isStatic ? repr::Pad::Zero : repr::Pad::Err) : repr::Pad::Opaque;
  padsKnown = false;
  if (obj) {
    m.cres = true;
    m.cresObj = *obj;
    m.cresStatic = isStatic;
    m.cresAlloc = a;
  }
  Loc l{a, {}, pathN};
  for (u32 i = 0; i < pathN; i++) l.path[i] = path[i];
  if (m.byCtor(e)) m.setStateAt(l, CState::Unconstructed);
  bool ok = m.full([&] { return m.initSub(l, e); });
  if (m.stopped) {
    stopWhyOf(m, out);
    return;
  }
  if (!ok) {
    out.why = NotConst::Exception;
    return;
  }
  if (m.leaked()) {
    out.why = NotConst::NewStorage;
    return;
  }
  u32 buf[kMaxPath];
  TypeId st = m.typeAt(ty, path, pathN);
  // the subobject a most derived object unless it is a base class subobject (Layouts.latticeRoot), which has its
  // non-virtual part only (S56)
  bool nv = pathN > 0 && m.baseStep(l, pathN - 1);
  if (!objVals(m, a, st, m.cellIndex(ty, path, pathN), buf, 0, vals, paths, out, 1000, nv)) return;
  out.ok = true;
  // S85 (foldedPads): the padding states the initialization gave the subobject's bytes (a base class subobject's non-virtual
  // part), by their offsets from it, each byte a range of the allocation's holds; none where the machine does not know them
  u64 lo, hi;
  m.subRange(l, lo, hi);
  const Alloc& al = m.allocs[a];
  if (!m.padKnown(al) || hi - lo > 65536) return;
  padsKnown = true;
  for (u64 x = lo; x < hi; x++) {
    bool changed = false;
    for (u32 i = al.pads; i != NONE && !changed; i = m.padEntries[i].next)
      changed = m.padEntries[i].lo <= x && x < m.padEntries[i].hi;
    if (!changed) continue;
    repr::Pad p = m.padAt(al, x);
    PadRange r{x - lo, x - lo + 1, static_cast<u8>(p.k), p.v};
    if (pads.n > 0 && pads[pads.n - 1].hi == r.lo && pads[pads.n - 1].k == r.k && pads[pads.n - 1].v == r.v) pads[pads.n - 1].hi = r.hi;
    else pads.push(r);
  }
}

// constEvalDestroy in Const.lean (S55): [expr.const.defns]/3's hypothetical expression destroying the object `o` of type
// `ty`, its values those constant evaluation has, its lifetime considered to start within the evaluation.
void constEvalDestroy(const Target& t, const Program& prog, Types& types, const ConstQuery& q, const Obj& o, bool isStatic,
                      TypeId ty, ConstResult& out) {
  Machine m(t, prog, types);
  m.cq = &q;
  m.stepLimit = 64ull * q.steps + 1000000;
  out = ConstResult{};
  u32 a = 0;
  bool ok = m.outsideVar(o, isStatic, a);
  if (ok) {
    for (u32 i = 0; i < m.outside.n; i++)
      if (m.outside[i].alloc == a) {
        for (u32 j = i + 1; j < m.outside.n; j++) m.outside[j - 1] = m.outside[j];
        m.outside.n--;
        break;
      }
    ok = m.full([&] { return m.destroyObj(Loc{a, {}, 0}, ty); });
  }
  if (m.stopped) {
    stopWhyOf(m, out);
    return;
  }
  if (!ok) {
    out.why = NotConst::Exception;
    return;
  }
  if (m.leaked()) {
    out.why = NotConst::NewStorage;
    return;
  }
  out.ok = true;
}

int run(const Target& t, const Program& prog, const Types& types, FILE* out, FILE* outcome) {
  // the element types of string literal objects must exist before the table is frozen
  Types& mut = const_cast<Types&>(types);
  Machine m(t, prog, mut);
  u64 v = 0;
  bool ok = m.runProgram(v);
  fwrite(m.output.p, 1, m.output.n, out);
  fflush(out);
  if (ok) {
    fprintf(outcome, "exit %lld\n", static_cast<long long>(v));
    return 0;
  }
  if (!m.stopped) {
    fprintf(outcome, "internal: an exception outside the program\n");
    return 3;
  }
  fprintf(outcome, "%s\n", m.stopMsg);
  if (strncmp(m.stopMsg, "not in the reference yet", 24) == 0) return 4;
  return strncmp(m.stopMsg, "internal", 8) == 0 ? 3 : 1;
}

}  // namespace lang
