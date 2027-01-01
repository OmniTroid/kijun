// expect: exit 8
// [class.copy.ctor]/16, [class.copy.assign]/13 (S88): an array of unions in a class, each copied by its object representation:
// `b.u[1]`'s byte is `a.u[1]`'s, 1, `b.u[0].i` 2. Clang 21 and GCC 16 exit 8
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
struct A { U u[2]; };
int main() { A a; a.u[0].i = 2; a.u[1].i = 1; a.u[1].e = E(); A b = a; return rd(&b.u[1]) + b.u[0].i + 5; }
