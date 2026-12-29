// expect: ill-formed
// [expr.const.core]/2, [basic.life]/7, /8 (S60): a member call through a variant member that is not active is undefined, so not a
// constant expression
struct S { constexpr int g() const { return 4; } };
union U { S s; int i; constexpr U() : i(1) {} };
constexpr U u;
static_assert(u.s.g() == 4);
int main() { return 0; }
