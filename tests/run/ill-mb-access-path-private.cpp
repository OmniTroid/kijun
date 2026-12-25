// expect: ill-formed
// [class.access.base]/5, /6: `d.A::m` names m designated in A, but A is a private
// base of D, so the object expression does not convert to A* outside D
struct L { int m; };
struct A : L { };
struct B : L { };
struct D : private A, public B { };
int main() { D d; d.B::m = 1; return d.A::m; }
