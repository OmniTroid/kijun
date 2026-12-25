// expect: ill-formed
// [expr.prim.id.general]/4: a data member of the enclosing class named in a member function of a local class
struct S { int m; int f() { struct L { int g() { return m; } }; return L{}.g(); } }; int main() { return S{1}.f(); }
