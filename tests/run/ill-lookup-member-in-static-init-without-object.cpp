// expect: ill-formed
// [expr.prim.id.general]/4: outside an unevaluated operand a non-static data member is named
// without an object only to form a pointer to member; the initializer of a static data member is
// not in a member function, so no (*this) transformation applies (/2).
struct S { int a; static const int n = a; };
int main() { return S::n; }
