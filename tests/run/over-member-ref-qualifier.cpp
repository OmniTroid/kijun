// expect: exit 111
// [over.match.funcs.general]/4: with the ref-qualifier `&` the implicit object parameter is an
// lvalue reference, with `&&` an rvalue reference: an lvalue calls the first, a prvalue the second
// (an lvalue reference to non-const binds no rvalue, [dcl.init.ref]/5); of `const &` and `&&` an
// rvalue prefers the rvalue reference ([over.ics.rank]/3.2.3).
struct X {
  int f() & { return 1; }
  int f() && { return 10; }
  int g() const & { return 100; }
  int g() && { return 1000; }
};
X make() { return X(); }
int main() {
  X x;
  const X cx;
  return x.f() + make().f() + X().f() * 0 + cx.g() + x.g() * 0 + (X().g() - 1000);
}
