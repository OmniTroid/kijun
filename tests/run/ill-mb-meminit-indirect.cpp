// expect: ill-formed
// [class.base.init]/2: a mem-initializer naming an indirect base class that is not also a direct
// base class is ill-formed
struct A { A(int) { } A() { } };
struct B : A { };
struct X { };
struct C : B, X { C() : A(1) { } };
int main() { C c; return 0; }
