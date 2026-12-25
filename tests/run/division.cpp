// expect: exit 15
// [expr.mul]
int main() {
  int r = 0;
  if (-7 / 2 == -3) r += 1;                 // truncation toward zero
  if (-7 % 2 == -1) r += 2;
  if (7 / -2 == -3 && 7 % -2 == 1) r += 4;
  unsigned u = 7;
  if (u / 2 == 3) r += 8;
  return r;
}
