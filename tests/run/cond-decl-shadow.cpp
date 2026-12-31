// expect: exit 24
// [stmt.pre]/7: a condition that can be resolved as an expression or a condition-declaration is the latter, so
// `S(x) = S{2}` declares a variable `x`, hiding the outer one; [basic.scope.block]/2's bullet: a substatement that is
// itself a selection or iteration statement has no conflict with the enclosing condition's declaration
using S = int;
int x = 5;
int main() {
  int s = 0;
  if (S(x) = S{2}) s += x;
  s += x;
  if (int x = 3) if (int x = 4) s += x;
  while (int x = 0) {}
  for (int i = 0; int k = 2 - i; ++i) for (int k = 0; k < 2; ++k) s += k + 1;
  int y = 1;
  if (int y = 10) s += y;
  return s + y - 4;
}
