// [class.union.general]/5, [obj.lifetime]/5, [dcl.constexpr]/4 (S87): the same creation in a constexpr constructor, the object then read at
// run time. Same commands. Clang 21.1.8: exit 7 at -O0 and -O2 (its constant evaluator gives the byte 0). GCC 16.2.0: exit 8 at -O0 and
// -O2 (the old member's 1). kijun: exit 8; catalogue constexpr-union-active-member-switch-padding (Clang), probes in tests/deviations.
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; constexpr U(int) : i(1) { e = E(); } };
int main() { constexpr U u(0); return rd(&u) + 7; }
