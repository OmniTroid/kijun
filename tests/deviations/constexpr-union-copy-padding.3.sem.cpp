// expect: exit 8
// [class.copy.ctor]/16, [class.copy.assign]/13, [dcl.constexpr]/4 (S88; MODEL.md 9.1's S88 [D]): a copy within a constexpr function
// whose result is folded into an automatic constexpr variable (MODEL.md 9.2's S85 [D]). Clang 21 exit 7, GCC 16 exit 8
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
constexpr U mk() { U u; u.i = 1; u.e = E(); return u; }
constexpr U f() { U u; u.i = 1; u.e = E(); U v = u; return v; }
int main() { constexpr U w = f(); return rd(&w) + 7; }
