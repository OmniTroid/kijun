// expect: ill-formed
// [basic.scope.block]/2: a declaration in the substatement of a for statement conflicts with one of
// its init-statement, a typedef-name too.
int main() {
  for (int i = 0; i < 1; i++) { typedef int i; }
  return 0;
}
