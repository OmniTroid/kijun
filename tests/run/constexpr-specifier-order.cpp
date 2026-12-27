// expect: exit 15
// [dcl.spec.general]/1: the decl-specifiers in any order: constexpr after const and the type keywords, and beside
// static and inline
int constexpr a = 1;
int const constexpr b = 2;
const constexpr int c = 3;
inline constexpr int d = 4;
constexpr inline int e = 5;
int main() {
  constexpr static int f = 0;
  return a + b + c + d + e + f;
}
