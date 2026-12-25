// expect: ill-formed
// [expr.prim.this]/4: in a const member function `this` points to const, so its members are const
struct S { int m; void f() const { m = 1; } }; int main() { S s{}; s.f(); }
