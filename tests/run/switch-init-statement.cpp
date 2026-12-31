// expect: exit 28
// [stmt.pre]/1, [stmt.switch]/7: a switch statement's init-statement, in its block scope with the condition
extern "C" int putchar(int);
struct S { int v; ~S() { putchar('d'); putchar('0' + v); } };
int main() {
  int s = 0;
  switch (int a = 3, b = 4; a + b) { case 7: s += a * b; break; default: s -= 100; }
  switch (using T = long; T(2)) { case 2: s += 2; }
  switch (S t{5}; t.v) { case 5: putchar('c'); s += t.v; break; }
  putchar('|');
  switch (int x = 1; int y = x + 1) { case 2: s += y; break; }
  switch (enum K { k0, k1 } k = k1; k) { case k1: s += 7; break; case k0: break; }
  putchar('\n');
  return s;
}
