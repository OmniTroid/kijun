// expect: ill-formed
// [expr.prim.id.general]/4: a static member function names a non-static data member without an object
struct S { int v; static int f() { return v; } }; int main() { return S::f(); }
