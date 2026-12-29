// expect: ill-formed
// [expr.const.core]/2, [basic.life]/1, /7 (S60): within a constant evaluation, a virtual call through a polymorphic variant
// member after another member became active by assignment
struct P { constexpr virtual int f() const { return 4; } };
union U { P p; int i; constexpr U() : p() {} constexpr ~U() {} };
constexpr int g() { U u; u.i = 3; return u.p.f(); }
static_assert(g() == 4);
int main() { return 0; }
