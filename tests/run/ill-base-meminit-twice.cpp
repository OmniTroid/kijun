// expect: ill-formed
// [class.base.init]/5: the base class initialized by two mem-initializers
struct A { int a; A(int v) : a(v) {} }; typedef A T; struct B : A { B() : A(1), T(2) {} }; int main() { B b; return 0; }
