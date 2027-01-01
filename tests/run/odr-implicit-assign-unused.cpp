// expect: exit 0
// [basic.def.odr]/9, [class.copy.assign]/10: S's implicit copy assignment operator is defined only if odr-used, and only its
// definition odr-uses M::operator=; nothing uses it, so M::operator= needs no definition (S89; before, a false ill-formed report)
struct M { M& operator=(const M&); };
struct S { M m; };
int main() { return 0; }
