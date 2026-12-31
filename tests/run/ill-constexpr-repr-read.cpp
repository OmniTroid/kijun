// expect: ill-formed
// [expr.const.core]/2 (S80, S70's voidPtrOk): the conversion from void* to unsigned char* of a pointer to an int in a constant
// evaluation, before any read of the representation
constexpr int f() { int x = 257; return *static_cast<unsigned char*>(static_cast<void*>(&x)); }
static_assert(f() == 1);
