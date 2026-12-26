// expect: undefined: a non-static member of an object referred to after its destructor finished [class.cdtor]/1
// [class.cdtor]/1: in B's destructor, which runs after the destruction of D's member m has completed
// ([class.dtor]/13), `p->v` refers to a non-static member of m, whose destructor is not trivial. Clang
// and GCC do not diagnose it at run time.
struct M { int v = 3; ~M() {} };
struct B { M* p = nullptr; int r = 0; ~B() { if (p) r = p->v; } };
struct D : B { M m; D() { p = &m; } };
int main() { { D d; } return 0; }
