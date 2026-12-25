// expect: ill-formed
// [class.base.init]/2: a mem-initializer names a direct base class, not an indirect one
struct A { int a; A() : a(1) {} }; struct B : A { }; struct C : B { C() : A() {} }; int main() { C c; return 0; }
