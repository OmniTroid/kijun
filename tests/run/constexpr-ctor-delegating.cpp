// expect: exit 12
// [class.base.init]/6, /11: a delegating constructor's target runs first, then its own body, in the constant
// evaluation as at run time (6 * 2 = 12)
struct S {
  int v;
  constexpr S(int x) : v(x) {}
  constexpr S() : S(5) { v = (v + 1) * 2; }
};
constexpr int f() { S s; return s.v; }
static_assert(f() == 12);
int main() { return f(); }
