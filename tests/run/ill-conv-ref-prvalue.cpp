// expect: ill-formed
// [dcl.init.ref]/5: a reference to a non-const base class does not bind to a prvalue of a derived class
struct B { int b = 0; }; struct D : B { }; int main() { B& r = D(); return r.b; }
