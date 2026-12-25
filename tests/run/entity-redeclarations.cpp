// expect: exit 0
// [basic.link]/8, [basic.scope.scope]/4: the declarations of a function with the same
// parameter-type-list ([dcl.fct]/5: without top-level cv-qualifiers) declare one function, whichever
// comes first, and a call names that function whether it precedes the definition or follows it;
// [dcl.link]/6: a redeclaration without a linkage specification keeps C language linkage.
extern "C" int putchar(int);
int f(int);
int f(double);
int f(const int);
int g() { return f(1) * 10 + f(1.0); }
int f(int x) { return x + 1; }
int f(double) { return 7; }
int putchar(int);
struct S {
  int m(int) const;
  int m(long);
  static int s(int);
};
int S::m(long) { return 3; }
int S::s(int x) { return x * 2; }
int S::m(int) const { return 4; }
int main() {
  S a;
  const S b{};
  putchar('0' + f(2));
  putchar('\n');
  return (g() == 27 && b.m(1) == 4 && a.m(1L) == 3 && S::s(5) == 10 && a.s(1) == 2) ? 0 : 1;
}
