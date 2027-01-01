// expect: exit 0
// [basic.def.odr]/9, [class.copy.assign]/10: the same for a base class's assignment operator (S89; before, a false ill-formed
// report)
struct M { M& operator=(const M&); };
struct S : M { };
int main() { return 0; }
