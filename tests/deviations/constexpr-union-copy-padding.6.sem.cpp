// expect: exit 8
// [class.copy.ctor]/16, [class.copy.assign]/13, [dcl.constexpr]/4 (S88; MODEL.md 9.1's S88 [D]): the memberwise copy of a class with
// a union member within a constexpr function ([class.copy.ctor]/15, /16). Clang 21 exit 7, GCC 16 exit 8
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
constexpr U mk() { U u; u.i = 1; u.e = E(); return u; }
struct A { U u; int k; };
constexpr A f() { A a; a.u.i = 1; a.u.e = E(); a.k = 2; A b = a; return b; }
int main() { constexpr A w = f(); return rd(&w) + 7; }
