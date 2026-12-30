// expect: exit 0
// [expr.const.core]/2, [expr.delete]/5 (S64): an array of a class with constexpr constructors and destructors in a constant
// evaluation: constructed in order of increasing address, destroyed in reverse order
struct S {
  int* lg;
  constexpr S(int* l) : lg(l) { *lg = *lg * 10 + 1; }
  constexpr ~S() { *lg = *lg * 10 + 2; }
};
constexpr int f() { int l = 0; S* p = new S[2]{&l, &l}; delete[] p; return l; }
static_assert(f() == 1122);
struct T { int* lg; int i; constexpr T() : lg(nullptr), i(0) {} constexpr ~T() { if (lg) *lg = *lg * 10 + i; } };
constexpr int g(int n) { int lg = 0; T* p = new T[n]; for (int i = 0; i < n; ++i) { p[i].lg = &lg; p[i].i = i + 1; } delete[] p; return lg; }
static_assert(g(3) == 321);
int main() { return f() - 1122 + g(2) - 21; }
