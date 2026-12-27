// expect: ill-formed
// [expr.type.conv]/2, [expr.type]/2: `CS{1}` with `typedef const S CS;` is a prvalue of type `const S`, on
// which a non-const member function is not called ([over.match.funcs.general]/5)
struct S { int a; int f() { return a; } };
typedef const S CS;
int main() { return CS{1}.f(); }
