// expect: exit 0
// [dcl.constexpr]/1, [dcl.inline]: `inline` beside `constexpr`, redundant, in either order
inline constexpr int f() { return 1; }
constexpr inline int g() { return 2; }
int main() { return f() + g() - 3; }
