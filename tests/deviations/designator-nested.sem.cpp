// expect: ill-formed
// [dcl.init.general]/1: a designator is a dot and an identifier
struct B { int z; }; struct A { B b; int y; }; int main() { A a = {.b.z = 1}; return a.b.z; }
