// expect: exit 21
// [over.match.funcs.general]/4: the implicit object parameter of `f()` is `X&`, of `f() const`
// `const X&`; a non-const object binds both and [over.ics.rank]/3.2.6 prefers the less qualified
// reference, a const object binds only the second ([over.call.func]/2).
struct X {
  int f() { return 1; }
  int f() const { return 2; }
};
int main() {
  X x;
  const X cx;
  return x.f() + cx.f() * 10;
}
