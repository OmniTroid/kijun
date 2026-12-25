// expect: ill-formed
// [class.base.init]/2: a mem-initializer names a class that is not a base class
struct A { int a; }; struct X { int x; }; struct B : A { B() : X() {} }; int main() { B b; return 0; }
