// expect: ill-formed (no diagnostic required)
// [basic.def.odr]/8: D's implicitly declared destructor is virtual (it overrides B's) and not pure, so odr-used and implicitly
// defined ([class.dtor]/11), and its definition calls ~S ([class.dtor]/13), odr-used and not defined (/9, /12; S89)
struct S { ~S(); };
struct B { virtual ~B() {} };
struct D : B { S s; };
int main() { return 0; }
