// expect: ill-formed
// [class.base.init]/5: a ctor-initializer with two mem-initializers for one base class
struct A { A(int) { } };
struct B { B() { } };
typedef A T;
struct C : A, B { C() : A(1), B(), T(2) { } };
int main() { C c; return 0; }
