// expect: exit 8
// [class.copy.ctor]/16, [class.copy.assign]/13 (S88): a union nested in a union: the outer one's copy copies the inner one's bytes.
// Clang 21 and GCC 16 exit 8
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
union V { U u; long l; };
int main() { V x; x.u.i = 1; x.u.e = E(); V y = x; return rd(&y) + 7; }
