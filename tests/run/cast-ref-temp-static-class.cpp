// expect: exit 3
// [expr.static.cast]/5: static_cast<const S&>(S{1}) is `const S& t(S{1});`, the result the invented variable: an lvalue
// designating the temporary, destroyed at the end of the full-expression ([class.temporary]/4), as a function argument,
// as the operand of member access and discarded
extern "C" int putchar(int);
struct S { int v; ~S() { putchar(48 + v); } };
int f(const S& s) { putchar('f'); return s.v; }
int main() {
  int x = f(static_cast<const S&>(S{1}));
  putchar('|');
  int y = static_cast<const S&>(S{2}).v;
  putchar('|');
  static_cast<const S&>(S{3});
  putchar('|');
  putchar('\n');
  return x + y;
}
