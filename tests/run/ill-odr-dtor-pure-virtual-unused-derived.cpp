// expect: ill-formed (no diagnostic required)
// [basic.def.odr]/8: D's implicitly declared destructor is virtual and not pure, so it is odr-used and implicitly defined
// ([class.dtor]/11), and its definition calls B's ([class.dtor]/13), odr-used and not defined (/9, /12; MODEL.md 14's S89 [I],
// docs/UNCLEAR.md's [class.dtor]/12 entry: no object of D is created)
struct B { virtual ~B() = 0; };
struct D : B { };
int main() { return 0; }
