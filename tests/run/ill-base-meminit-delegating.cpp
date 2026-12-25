// expect: ill-formed
// [class.base.init]/6: a delegating constructor has no other mem-initializer
struct A { int a; A() : a(0) {} }; struct B : A { int b; B(int v) : b(v) {} B() : A(), B(1) {} }; int main() { B b; return 0; }
