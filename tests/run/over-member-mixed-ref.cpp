// expect: exit 12
// [basic.scope.scope]/3, /4: `f()` and `f() const &` have object parameters `X&` and `const X&`,
// which do not correspond, so they are overloads; a non-const lvalue prefers `X&` (/3.2.6) and a
// const one binds only `const X&`.
struct X {
  int f() { return 2; }
  int f() const & { return 10; }
};
int main() { X x; const X cx; return x.f() + cx.f(); }
