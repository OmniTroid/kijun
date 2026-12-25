// expect: ill-formed
// [dcl.init.general]/16.6.2.1, [dcl.init.ref]/4: a copy from a derived class through an inaccessible base
struct B { int b = 0; }; struct D : protected B { }; int main() { D d; B b = d; return b.b; }
