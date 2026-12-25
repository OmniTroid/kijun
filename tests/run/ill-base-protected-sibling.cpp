// expect: ill-formed
// [class.protected]/1: a protected member accessed through an object of a sibling class
struct B { protected: int i = 1; }; struct D1 : B { }; struct D2 : B { int f(D1& d) { return d.i; } }; int main() { D1 a; D2 b; return b.f(a); }
