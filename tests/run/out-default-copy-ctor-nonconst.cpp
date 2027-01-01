// expect: exit 6
// [dcl.fct.def.default]/4's example: `S::S(S&) = default;` defines the private copy constructor `S(S&)` declared in the class;
// /2 lets it take `S&` where the implicitly declared one would take `const S&` (S86)
struct S {
  S() = default;
  int get() const { return i; }
  void set(int v) { i = v; }
  static int copy(S& s) { S t(s); return t.i; }
private:
  int i = 0;
  S(S&);
};
S::S(S&) = default;
int main() { S s; s.set(6); return S::copy(s); }
