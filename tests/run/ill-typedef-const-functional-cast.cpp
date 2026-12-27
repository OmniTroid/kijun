// expect: ill-formed
// [expr.type.conv]/2, [expr.static.cast]/4, [expr.type]/2: `CS(s)` is a prvalue of type `const S`
struct S { int a; int f() { return a; } };
typedef const S CS;
int main() { S s{3}; return CS(s).f(); }
