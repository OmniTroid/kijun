// expect: exit 0
// expect rtl: exit 0
// [intro.execution]/10: the operands of +, <, the pointer operators and the floating-point
// operators are unsequenced; the calls in them are indeterminately sequenced (/12). Each line
// is "ab" or "ba".
extern "C" int putchar(int);
int p(int c) { putchar(c); return c; }
double d(int c) { putchar(c); return c; }
int a[4];
int* q(int c) { putchar(c); return a + 1; }
int main() {
  int r = p('a') + p('b'); putchar('\n');
  r += p('a') < p('b'); putchar('\n');
  r += p('a') == p('b'); putchar('\n');
  double x = d('a') * d('b'); putchar('\n');
  r += d('a') < d('b'); putchar('\n');
  int* s = q('a') + (p('b') - 'b'); putchar('\n');
  r += q('a') - q('b'); putchar('\n');
  r += q('a') == q('b'); putchar('\n');
  r += q('a') < q('b'); putchar('\n');
  return (x > 0 && s == a + 1 && r == 'a' + 'b' + 1 + 1 + 1) ? 0 : 1;
}
