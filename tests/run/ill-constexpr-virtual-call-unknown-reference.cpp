// expect: ill-formed
// [expr.const.core]/2, /9's example: a virtual call on a reference not usable in constant expressions, treated as binding
// to an unspecified object whose dynamic type is constexpr-unknown
struct Swim { virtual constexpr int lochte() { return 12; } int coughlin = 12; };
void splash(Swim& swam) {
  static_assert(swam.lochte() == 12);
}
int main() { Swim s; splash(s); return 0; }
