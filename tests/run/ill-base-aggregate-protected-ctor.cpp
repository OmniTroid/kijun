// expect: ill-formed
// [dcl.init.aggr]/1 (note): aggregate initialization does not access a protected constructor of a base class
struct A { protected: A() {} }; struct B : A { int x; }; int main() { B b{}; return b.x; }
