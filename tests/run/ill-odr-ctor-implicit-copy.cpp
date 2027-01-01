// expect: ill-formed
// [class.copy.ctor]/12, /15, [basic.def.odr]/9: the copy odr-uses S's implicit copy constructor, whose definition odr-uses
// M(const M&), not defined (/12; S89; before, an internal error)
struct M { M(); M(const M&); };
M::M() {}
struct S { M m; };
int main() { S a; S b = a; return 0; }
