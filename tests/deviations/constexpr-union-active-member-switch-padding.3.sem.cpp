// expect: exit 8
// [class.union.general]/5, [obj.lifetime]/5, [stmt.dcl]/3 (S87): as probe 1, for a block variable with static storage duration. Clang 21
// exit 7, GCC 16 exit 8
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; constexpr U(int) : i(1) { e = E(); } };
int main() { static constexpr U u(0); return rd(&u) + 7; }
