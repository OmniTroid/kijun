// expect: ill-formed
// [expr.prim.this]: there is no this in a static member function
struct S { int v; static int f() { return this->v; } }; int main() { return S::f(); }
