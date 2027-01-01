// expect: ill-formed (no diagnostic required)
// [basic.def.odr]/8, [dcl.fct.default]/9: a default argument is a potentially evaluated expression ("a parameter shall not
// appear as a potentially evaluated expression in a default argument"), so it odr-uses f, not defined (/12; S89)
int f();
void g(int = f());
int main() { return 0; }
