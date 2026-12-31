// expect: erroneous: use of an erroneous value of unsigned char type [basic.indet]/2
// [dcl.init.list]/3.4, [dcl.init.aggr]/5 (S81; MODEL.md 9.1's S81 [I], docs/UNCLEAR.md): B b{} is aggregate initialization, a
// copy-initialized from {} (zero), the padding bits not initialized, so erroneous with automatic storage duration; Clang 21 and
// GCC 16 return 0
struct B { unsigned a : 3; };
static unsigned char rd(const void* p) { return *static_cast<const unsigned char*>(p); }
int main() { B b{}; return rd(&b); }
