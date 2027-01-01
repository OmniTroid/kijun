// expect: exit 8
// [class.copy.ctor]/16, [class.copy.assign]/13 (S88): a static source whose member changed at run time, and a static source without
// an active member assigned over `w.i` (zero). Clang 21 and GCC 16 exit 8
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
U g;
U h;
int main() { g.i = 1; g.e = E(); U v = g; U w{.i = 3}; w = h; return rd(&v) + rd(&w) + 7; }
