// expect: ill-formed
// [class.base.init]/9, [dcl.init.general]/7: a base class without a default constructor and no mem-initializer for it
struct A { int a; A(int v) : a(v) {} }; struct B : A { B() {} }; int main() { B b; return 0; }
