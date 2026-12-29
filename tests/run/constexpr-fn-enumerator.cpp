// expect: exit 18
// [dcl.enum]/5, [expr.const.core]/2: enumerator values calling constexpr functions (S52)
constexpr int f() { return 1; }
constexpr int twice(int v) { return 2 * v; }
enum { a = f(), b = twice(a + 2), c = twice(b) };
int main() { return a + b + c - 7 + 6; }
