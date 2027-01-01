// expect: exit 9
// [class.copy.ctor]/15, /16, [class.copy.assign]/12, /13 (S88): a class with a union member copied memberwise, the union by its
// object representation: `b`'s and `c`'s byte 0 is `a.u`'s, 1. Clang 21 and GCC 16 exit 9. Before S88 a stop
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
struct A { U u; int k; };
int main() { A a; a.u.i = 1; a.u.e = E(); a.k = 2; A b = a; A c{}; c = a; return rd(&b) + rd(&c) + 7; }
