// expect: exit 8
// [class.copy.ctor]/16, [class.copy.assign]/13, [dcl.constexpr]/4 (S88; MODEL.md 9.1's S88 [D]): an assignment within a constexpr
// function ([class.copy.assign]/13), into an automatic and a block variable with static storage duration (1 + 1 + 6). Clang 21 exit
// 6, GCC 16 exit 8
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
constexpr U mk() { U u; u.i = 1; u.e = E(); return u; }
constexpr U f() { U u; u.i = 1; u.e = E(); U w; w = u; return w; }
int main() { constexpr U w = f(); static constexpr U s = f(); return rd(&w) + rd(&s) + 6; }
