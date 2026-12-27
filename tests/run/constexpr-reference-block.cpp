// expect: exit 0
// [expr.const.init]/6, /7: references at block scope usable in constant expressions: to a variable with static
// storage duration, and to a static const integer
int g;
int main() {
  int& rg = g;
  static_assert(&rg == &g);
  static const int c = 3;
  const int& rc = c;
  static_assert(rc == 3);
  return rc - 3;
}
