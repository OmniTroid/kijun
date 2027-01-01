// expect: ill-formed (no diagnostic required)
// [basic.def.odr]/8: a virtual destructor that is not pure is odr-used, so it is defined (/12)
struct S { virtual ~S(); };
int main() { return 0; }
