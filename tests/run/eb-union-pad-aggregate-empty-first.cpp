// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [dcl.init.aggr]/6, [dcl.init.list]/3.4, [basic.indet]/1 (S87; MODEL.md 9.1's S87 [D]): `A a{}` copy-initializes `a.u` from {}, so
// its first member `e` from {}: aggregate initialization throughout, no zero-initialization of the union, whose byte keeps the
// erroneous value of automatic storage. Clang 21 and GCC 16 read 0 (an erroneous value may be 0). Before S87 a stop
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
struct A { U u; int k; };
int main() { A a{}; return rd(&a) + 7; }
