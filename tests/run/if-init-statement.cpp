// expect: exit 52
// [stmt.pre]/1, [stmt.if]/3: an if statement's init-statement, an expression-statement, a simple-declaration (several
// declarators, a class or enumeration definition) or an alias-declaration, in the if statement's block scope with the
// condition; the equivalent block, so its variables are destroyed when the if statement ends
extern "C" int putchar(int);
struct S { int v; ~S() { putchar('d'); putchar('0' + v); } };
int g = 0;
int main() {
  int s = 0;
  if (int i = 1, j = 2; i < j) s += i + j;
  if (g = 5; g) s += g;
  if (; s) s += 1;
  if (using T = int; true) { T t = 4; s += t; }
  if (typedef short U; sizeof(U) == 2) s += 2;
  if (struct P { int a, b; } p{3, 4}; p.a < p.b) s += p.a * p.b;
  if (enum Q { q0, q1, q2 } q = q2; q == q2) s += q;
  if (S t{7}; t.v == 7) { putchar('t'); s += t.v; } else putchar('e');
  putchar('|');
  if (int x = 2; int y = x * 3) s += y;
  if (int x = 0; x) s -= 100; else s += x + 10;
  putchar('\n');
  return s;
}
