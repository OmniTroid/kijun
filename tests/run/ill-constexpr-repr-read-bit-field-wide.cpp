// expect: ill-formed
// [expr.const.core]/2 (S82, S70's voidPtrOk): the conversion from void* to unsigned char* of a pointer to an S with a bit-field
// wider than its type in a constant evaluation; the constant mode reads no object representation
struct S { int x : 40; };
constexpr int f() { S s{5}; return *static_cast<unsigned char*>(static_cast<void*>(&s)); }
static_assert(f() == 5);
