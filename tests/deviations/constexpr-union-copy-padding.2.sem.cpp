// expect: exit 8
// [class.copy.ctor]/16, [class.copy.assign]/13, [dcl.constexpr]/4 (S88; MODEL.md 9.1's S88 [D]): as probe 1 at namespace scope
// (constant-initialized, [basic.start.static]/2). Clang 21 exit 7, GCC 16 exit 8
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
constexpr U mk() { U u; u.i = 1; u.e = E(); return u; }
constexpr U u = mk();
constexpr U v = u;
int main() { return rd(&v) + 7; }
