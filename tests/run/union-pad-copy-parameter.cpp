// expect: exit 8
// [expr.call]/7: a by-value parameter copy-initialized from `u`. Clang 21 and GCC 16 exit 8
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
int f(U p) { return rd(&p); }
int main() { U u; u.i = 1; u.e = E(); return f(u) + 7; }
