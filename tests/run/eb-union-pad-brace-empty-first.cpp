// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [dcl.init.aggr]/6, [dcl.init.list]/3.4 (S87): `U u{}` is aggregate initialization of the union, its first member copy-initialized
// from {}, no zero-initialization (docs/UNCLEAR.md's [dcl.init.general]/5, [basic.types.general]/4 entry): the byte stays erroneous.
// Clang 21 and GCC 16 read 0. Before S87 a stop
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
int main() { U u{}; return rd(&u) + 7; }
