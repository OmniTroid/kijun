// expect: exit 8
// [stmt.return]/2, [class.copy.elision]/1: the result object copy-initialized from a local (move-eligible, the implicit copy
// constructor selected: the same copy). Clang 21 and GCC 16 exit 8
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
U g() { U u; u.i = 1; u.e = E(); return u; }
int main() { U v = g(); return rd(&v) + 7; }
