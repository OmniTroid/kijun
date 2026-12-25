// expect: exit 4
// expect rtl: exit 6
// [expr.call]/8: indeterminately sequenced, not unsequenced, so `g(i++, i++)` is not undefined
// ([intro.execution]/10 does not apply); which argument sees 0 is unspecified.
int g(int a, int b) { return a - b; }
int main() {
  int i = 0;
  return g(i++, i++) + 5;
}
