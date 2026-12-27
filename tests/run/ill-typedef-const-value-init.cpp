// expect: ill-formed
// [expr.type.conv]/2, [expr.type]/2: `CS()` is a prvalue of type `const S`
struct S { int a; int f() { return a; } };
typedef const S CS;
int main() { return CS().f(); }
