// expect: exit 8
// [class.copy.ctor]/16, [class.copy.assign]/13, [dcl.constexpr]/4 (S88; MODEL.md 9.1's S88 [D]): a constexpr variable copy-
// initialized from a constexpr union at block scope: its byte is `u`'s, 1 (exit 8). Clang 21 exit 7, GCC 16 exit 8
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
constexpr U mk() { U u; u.i = 1; u.e = E(); return u; }
int main() { constexpr U u = mk(); constexpr U v = u; return rd(&v) + 7; }
