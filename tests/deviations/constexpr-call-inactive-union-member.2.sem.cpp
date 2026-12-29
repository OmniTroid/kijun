// expect: ill-formed
// [expr.const.core]/2, [basic.life]/7 (S60): a virtual call through a polymorphic variant member that is not the active
// member of a constexpr union: undefined, so not a constant expression
struct P { constexpr virtual int f() const { return 1; } };
union U { P p; int i; constexpr U() : i(1) {} constexpr ~U() {} };
constexpr U u;
static_assert(u.p.f() == 1);
int main() { return 0; }
