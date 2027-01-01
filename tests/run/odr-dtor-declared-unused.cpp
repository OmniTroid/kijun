// expect: exit 0
// [basic.def.odr]/9, /12: a destructor declared and never defined needs a definition only if it is odr-used, that is
// potentially invoked ([class.dtor]/14); nothing here invokes it (S89; before, a false ill-formed report)
struct S { ~S(); };
int main() { return 0; }
