// expect: exit 46
// [stmt.while], [stmt.do], [stmt.for], [stmt.break], [stmt.cont]
int main() {
  int r = 0;
  for (int i = 0; i < 10; i++) {
    if (i == 3) continue;
    if (i == 8) break;
    r += i;                                 // 0+1+2+4+5+6+7 = 25
  }
  int n = 0;
  do { n++; } while (n < 5);
  r += n;                                   // 30
  while (true) { if (++n == 21) break; }
  return r + n - 5;                         // 46
}
