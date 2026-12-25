// expect: ill-formed
// [expr.ref]/5: the class of the object expression is complete unless the access appears in the
// definition of that class; A is neither complete nor being defined here
struct A;
struct S { static A* p; static const int n = sizeof(p->x); };
int main() { return S::n; }
