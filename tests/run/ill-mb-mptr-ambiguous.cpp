// expect: ill-formed
// [expr.mptr.oper]/2: the class of the pointer to member is an ambiguous base of the object's class
struct A { int a; };
struct B : A { };
struct C : A { };
struct D : B, C { };
int main() { D d; int A::* p = &A::a; return d.*p; }
