// expect: exit 0
// [dcl.constexpr]/2: constexpr static and non-static member functions, `constexpr` before or after `static` and after the
// type ([dcl.spec.general]/1), called at run time
struct S {
  static constexpr int f(int x) { return x + 1; }
  constexpr static int g() { return 1; }
  int constexpr h() const { return 2; }
  static int constexpr k() { return 1; }
};
int constexpr t() { return 3; }
int main() { S s; return S::f(1) + S::g() + s.h() + S::k() + t() - 9; }
