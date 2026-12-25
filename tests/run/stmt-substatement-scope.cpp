// expect: exit 3
// [basic.scope.block]/1: each substatement of a selection or iteration statement introduces a
// block scope, so `int T` in it does not conflict with the typedef-name T of the enclosing block
// ([basic.scope.scope]/4), and what it declares is gone after it.
int main() {
  typedef int T;
  int x = 1;
  if (x) int T = 2;
  else int x = 5;
  while (x == 7) int T = 3;
  for (; x == 9;) int x = 4;
  do int T = 6; while (false);
  T y = 3;
  return x == 1 ? y : 0;
}
