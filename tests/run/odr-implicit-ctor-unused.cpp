// expect: exit 0
// [basic.def.odr]/9, [class.default.ctor]/4, [class.copy.ctor]/12: S's implicit constructors are not odr-used, so the
// constructors of M they would call need no definition (S89)
struct M { M(); M(const M&); };
struct S { M m; };
int main() { return 0; }
