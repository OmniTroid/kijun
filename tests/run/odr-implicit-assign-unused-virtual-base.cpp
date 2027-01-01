// expect: exit 0
// [basic.def.odr]/9, [class.copy.assign]/10, /12: the same for a virtual base class (S89; before, a false ill-formed report)
struct M { M& operator=(const M&); };
struct S : virtual M { };
int main() { return 0; }
