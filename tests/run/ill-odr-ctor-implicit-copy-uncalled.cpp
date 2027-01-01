// expect: ill-formed (no diagnostic required)
// [basic.def.odr]/8: the copy in g, a definition never called, odr-uses S's implicit copy constructor, implicitly defined
// ([class.copy.ctor]/12), whose definition odr-uses M(const M&), not defined (/12; S89)
struct M { M(const M&); M(); };
M::M() {}
struct S { M m; };
void g(S a) { S b = a; }
int main() { return 0; }
