// expect: exit 7
// [class.base.init]/7, [dcl.init.general]/8, [class.union.general]/2 (S85): a union's constexpr constructor value-initializes its
// member of an empty class, zero over the member's byte; the automatic constexpr union's folded form writes that range last, over
// the padding its own union step sets
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; constexpr U() : e() {} };
int main() { constexpr U u; return rd(&u) + 7; }
