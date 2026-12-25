// expect: ill-formed
// [dcl.init.ref]/4, /5: a reference to an inaccessible base class does not bind
struct B { int b = 0; }; struct D : private B { }; int main() { D d; B& r = d; return r.b; }
