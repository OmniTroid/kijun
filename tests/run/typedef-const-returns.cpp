// expect: exit 0
// [dcl.fct]/1, [expr.call]/15, [expr.type]/2: a return type of a type alias of a const-qualified type is
// part of the function type; a call of a function returning `const S` is a prvalue of type `const S`, which
// selects the const member function, initializes an `S` and binds a reference to const; one returning
// `const int` is a prvalue of type `int`
typedef const int CI;
struct S {
  int a;
  int f() const { return 1; }
  int f() { return 2; }
};
typedef const S CS;
CI ci() { return 3; }
CI ci();
CS cs() { return S{4}; }
const S cs2() { return S{5}; }
struct T {
  CS m() const { return S{6}; }
  CS n() const;
};
CS T::n() const { return S{7}; }
int main() {
  int x = ci();
  S s = cs();
  const S& r = cs2();
  T t;
  int k = cs().f() + cs2().f() + t.m().f() + t.n().f() + S{0}.f();
  return x + s.a + r.a + t.m().a + t.n().a + k - 31;
}
