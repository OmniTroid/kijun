// expect: exit 0
// [class.temporary]/4, /6: the temporary T{5} of the initializer of the array the reference extends is destroyed at the
// end of the full-expression, after f() is called; before S43 the extended temporary was declared first, a
// full-expression of its own, so T{5} was destroyed before f() was called ("tf|s"), a bug of S11
extern "C" int putchar(int);
struct T { int v; ~T() { putchar('t'); } };
struct S { int a[2]; ~S() { putchar('s'); } };
int f() { putchar('f'); return 0; }
int main() {
  { const int& r = S{{T{5}.v, 0}}.a[f()]; putchar('|'); if (r != 5) return 1; }
  putchar('\n');
  return 0;
}
