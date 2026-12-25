// expect: exit 21
// [dcl.meaning.general]/3, [class.mfct]/2: a definition outside the class names the overload with its
// parameter-type-list, cv-qualifier and ref-qualifier ([basic.scope.scope]/4).
struct X {
  int f(int);
  int f(int) const;
  int f() &&;
};
int X::f(int) { return 1; }
int X::f(int) const { return 10; }
int X::f() && { return 10; }
int main() {
  X x;
  const X cx;
  return x.f(0) + cx.f(0) + X().f();
}
