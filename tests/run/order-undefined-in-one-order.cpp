// expect: exit 5
// expect rtl: undefined: division by zero [expr.mul]/4
// [expr.call]/8: if the second argument is evaluated first it divides by zero. One of the
// executions the draft allows is undefined, so the program has undefined behavior
// ([intro.abstract]/5), though the left-to-right one exits with 5.
int g(int a, int b) { return b; }
int main() {
  int d = 0;
  return g(d = 2, 10 / d);
}
