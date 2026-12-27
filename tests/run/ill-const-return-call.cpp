// expect: ill-formed
// [expr.call]/15, [expr.type]/2: a call of a function returning `const S` is a prvalue of type `const S`, on
// which a non-const member function is not called; was accepted before S39
struct S { int a; int f() { return a; } };
const S g() { return S{2}; }
int main() { return g().f(); }
