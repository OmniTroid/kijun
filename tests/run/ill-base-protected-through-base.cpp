// expect: ill-formed
// [class.protected]/1: a protected member accessed through an object of the base class
struct B { protected: int i = 1; }; struct D : B { int f(B& b) { return b.i; } }; int main() { D d; return d.f(d); }
