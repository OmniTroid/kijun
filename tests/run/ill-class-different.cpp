// expect: ill-formed
// [dcl.init.general]/15: no conversion between different classes
struct A { int a; }; struct B { int a; }; int main() { A a{}; B b = a; return b.a; }
