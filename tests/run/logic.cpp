// expect: exit 7
// [expr.log.and], [expr.log.or], [expr.cond]: only the needed operand is evaluated
int count = 0;
int bump() { count++; return 1; }
int main() {
  int r = 0;
  if (!(0 && bump()) && count == 0) r += 1;
  if ((1 || bump()) && count == 0) r += 2;
  int x = 1 ? 2 : bump();
  if (x == 2 && count == 0) r += 4;
  return r;
}
