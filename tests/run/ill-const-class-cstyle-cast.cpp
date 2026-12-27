// expect: ill-formed
// [expr.cast]/4, [expr.type]/2: `(const S)s` is a prvalue of type `const S`; was accepted before S39
struct S { int a; int f() { return a; } };
int main() { S s{3}; return ((const S)s).f(); }
