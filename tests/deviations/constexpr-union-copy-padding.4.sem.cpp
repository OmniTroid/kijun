// expect: exit 8
// [class.copy.ctor]/16, [class.copy.assign]/13, [dcl.constexpr]/4 (S88; MODEL.md 9.1's S88 [D]): as probe 3 for a variable at
// namespace scope. Clang 21 exit 7, GCC 16 exit 8
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
constexpr U mk() { U u; u.i = 1; u.e = E(); return u; }
constexpr U f() { U u; u.i = 1; u.e = E(); U v = u; return v; }
constexpr U w = f();
int main() { return rd(&w) + 7; }
