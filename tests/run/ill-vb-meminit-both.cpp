// expect: ill-formed
// [class.base.init]/4 (its example): a mem-initializer-id that designates both a direct non-virtual
// base class and an indirect virtual base class is ill-formed
struct A { A() { } };
struct B: public virtual A { };
struct C: public A, public B { C(); };
C::C(): A() { }
int main() { C c; return 0; }
