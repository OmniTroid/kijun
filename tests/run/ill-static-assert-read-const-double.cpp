// expect: ill-formed
// [dcl.pre]/13, [expr.const.init]/6: a const variable of floating-point type is not potentially-constant
int main() {
  const double d = 1.0;
  static_assert(d == 1.0);
  return 0;
}
