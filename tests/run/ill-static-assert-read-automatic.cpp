// expect: ill-formed
// [dcl.pre]/13, [expr.const.core]/2: an automatic variable that is not const is not usable in constant expressions
// ([expr.const.init]/6, /7)
int main() {
  int x = 1;
  static_assert(x == 1);
  return 0;
}
