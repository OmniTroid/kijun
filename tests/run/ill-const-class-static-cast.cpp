// expect: ill-formed
// [expr.static.cast]/4, [expr.type]/2: `static_cast<const S>(s)` is a prvalue of type `const S`, on which a
// non-const member function is not called ([over.match.funcs.general]/5); was accepted before S39
struct S { int a; int f() { return a; } };
int main() { S s{3}; return static_cast<const S>(s).f(); }
