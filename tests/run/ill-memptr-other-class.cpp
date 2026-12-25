// expect: ill-formed
// [expr.mptr.oper]/2: the object is of the class of the pointer to member
struct A { int a; }; struct B { int a; }; int main() { B b{}; int A::* p = &A::a; return b.*p; }
