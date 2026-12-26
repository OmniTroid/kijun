// expect: exit 7
// [basic.lookup.elab]/1, [basic.lookup.general]/4: in member functions defined outside the class, `x`
// finds the data member and `struct x` the member class, in the body and in a parameter
struct S { int x = 3; struct x { int v; }; int f(); int g(struct x); };
int S::f() { struct x t{4}; return x + g(t); }
int S::g(struct x t) { return t.v - 4; }
int main() { S s; return s.f() + 4; }
