// expect: exit 8
// [stmt.return]/2: the result object copy-initialized from a parameter, itself copied from `u`. Clang 21 and GCC 16 exit 8
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
U h(U p) { return p; }
int main() { U u; u.i = 1; u.e = E(); U v = h(u); return rd(&v) + 7; }
