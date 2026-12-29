// expect: ill-formed
// [expr.const.core]/2, /9: a virtual call for an object not usable in constant expressions that an id-expression of the
// evaluation names (`f(d)`), whose dynamic type is constexpr-unknown, through a reference parameter
struct Swim { virtual constexpr int lochte() { return 12; } int coughlin = 12; };
Swim d;
constexpr int f(Swim& s) { return s.lochte(); }
static_assert(f(d) == 12);
int main() { return 0; }
