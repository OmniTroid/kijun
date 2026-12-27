// expect: ill-formed
// [expr.type.conv]/2, [expr.type]/2: `CS(4, 5)` is a prvalue of type `const S`
struct S { int a; S(int x, int y) : a(x + y) {} int f() { return a; } };
typedef const S CS;
int main() { return CS(4, 5).f(); }
