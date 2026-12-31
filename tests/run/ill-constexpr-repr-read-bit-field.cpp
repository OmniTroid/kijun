// expect: ill-formed
// [expr.const.core]/2 (S81, S70's voidPtrOk): the conversion from void* to unsigned char* of a pointer to a B in a constant
// evaluation, before any read of its bit-field's byte; the constant mode reads no object representation
struct B { unsigned a : 3; };
constexpr int f() { B b{5}; return *static_cast<unsigned char*>(static_cast<void*>(&b)); }
static_assert(f() == 5);
