// expect: ill-formed
// [expr.prim.this]/4: a const member function calls a non-const one for *this
struct S { int m; void g() {} void f() const { g(); } }; int main() { S s{}; s.f(); }
