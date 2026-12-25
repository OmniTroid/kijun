// expect: exit 0
// [expr.static.cast]/4: the operand of a cast to void is a discarded-value expression, to which
// the lvalue-to-rvalue conversion is not applied ([expr.context]/2), so nothing reads x or s.
// Both were read before, and the uninitialized x stopped the program as erroneous.
extern "C" int putchar(int);
struct S { int a; S() {} S(const S&) { putchar('c'); } };
int main() {
  int x;
  (void)x;
  static_cast<void>(x);
  S s;
  (void)s;
  (void)static_cast<const S&>(s);
  return 0;
}
