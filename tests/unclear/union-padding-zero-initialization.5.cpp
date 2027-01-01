// [dcl.init.general]/5, [dcl.init.aggr]/6 (S87): `U u{}` and `A a{}` (an aggregate with a union member) are aggregate initializations
// that zero-initialize no union: the byte of the empty first member keeps the storage's erroneous value, after the stack was dirtied.
// clang++|g++ -std=c++2c -pedantic-errors -O0|-O2 FILE && ./a.out; echo $?
// Clang 21.1.8 and GCC 16.2.0: exit 7 at -O0 and -O2 (both bytes 0), no sanitizer report. kijun: erroneous
// (tests/run/eb-union-pad-brace-empty-first.cpp, eb-union-pad-aggregate-empty-first.cpp).
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
struct A { U u; int k; };
__attribute__((noinline)) static int dirty() { volatile unsigned char b[64]; for (int i = 0; i < 64; i++) b[i] = 0xff; return b[3]; }
__attribute__((noinline)) static int use() { U u{}; A a{}; return rd(&u) + rd(&a); }
int main() { dirty(); return use() + 7; }
