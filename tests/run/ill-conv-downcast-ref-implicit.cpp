// expect: ill-formed
// [dcl.init.ref]/5: a reference to a derived class does not bind to an lvalue of the base class
struct B { int b = 0; }; struct D : B { }; int main() { B b; D& r = b; return r.b; }
