// expect: exit 34
// [dcl.constexpr]/1: a static data member declared constexpr on its first declaration is implicitly inline, so
// its declaration in the class is its definition and an odr-use needs no other ([class.static.data]/4,
// [basic.def.odr]/12); [depr.static.constexpr], [basic.def]/2: a redundant redeclaration outside the class with no
// initializer, with or without constexpr
struct S {
  static constexpr int n = 5;
  static constexpr int m{6};
  static constexpr double d = 1.5;
  static constexpr int a[2] = {3, 4};
  static inline const int i = 7;
  static constexpr int j = i + n;      // 12
  int f : n;
};
constexpr int S::n;
const int S::m;
int main() {
  const int* p = &S::n;
  const int& r = S::m;
  return *p + r + (int)(S::d * 2) + S::a[1] + *S::a - S::j + S::i + 18;   // 5 + 6 + 3 + 4 + 3 - 12 + 7 + 18
}
