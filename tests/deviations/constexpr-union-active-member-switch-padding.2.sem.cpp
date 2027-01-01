// expect: exit 8
// [class.union.general]/5, [obj.lifetime]/5, [basic.start.static]/2 (S87): as probe 1, for a constant-initialized variable at namespace
// scope: the folded form's byte is `i`'s 1, not the zero of static storage. Clang 21 exit 7, GCC 16 exit 8
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; constexpr U(int) : i(1) { e = E(); } };
constexpr U g(0);
int main() { return rd(&g) + 7; }
