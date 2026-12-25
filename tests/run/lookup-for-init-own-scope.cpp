// expect: exit 3
// [basic.scope.block]/1: the init-statement of a for statement is in the for statement's own block
// scope, so it does not conflict with a typedef-name of the enclosing block ([basic.scope.scope]/4).
int main() {
  typedef int T;
  int s = 0;
  for (int T = 0; T < 3; T++) s += 1;
  T r = s;
  return r;
}
