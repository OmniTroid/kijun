// expect: ill-formed
// [class.base.init]/2: a mem-initializer names a member of the base class, not a direct member
struct A { int a; }; struct B : A { B() : a(1) {} }; int main() { B b; return 0; }
