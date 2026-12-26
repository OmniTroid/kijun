// expect: ill-formed
// [over.match.funcs.general]/9: B(const B&) inherited from B, with one argument, B reference-related to B and B to D,
// is not a candidate; D's own constructors cannot take a B
struct B { int v; B(int x) : v(x) { } };
struct D : B { using B::B; };
int main() { B b(1); D d(b); return d.v; }
