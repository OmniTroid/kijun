// expect: exit 5
// [namespace.udecl]/1: "class and enumeration declarations that would be discarded are merely ignored when
// checking for ambiguity": `using B::g;` names both the member class `B::g` and the function `B::g`, which
// a call finds ([basic.lookup.general]/4) and `struct D::g` the class
struct B { struct g { int v; }; int g(int a) { return a; } };
struct D : B { using B::g; };
int main() { D d; struct D::g t{2}; return d.g(3) + t.v; }
