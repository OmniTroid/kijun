// expect: ill-formed
// [dcl.init.ref]/5: a reference to a non-const base class does not bind to a const derived object
struct B { int b = 0; }; struct D : B { }; int main() { const D d; B& r = d; return r.b; }
