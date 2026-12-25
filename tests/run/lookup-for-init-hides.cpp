// expect: exit 12
// [stmt.for]/1, [basic.scope.block]/1: a variable declared in the for-init-statement hides a
// typedef-name in the loop only
typedef int T;
int main() {
  int s = 0;
  for (int T = 0; T < 4; T++) s += T * 2;
  T z = s;
  return z;
}
