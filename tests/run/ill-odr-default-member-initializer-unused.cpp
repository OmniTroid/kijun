// expect: ill-formed (no diagnostic required)
// [basic.def.odr]/8: the default member initializer is a potentially evaluated expression that names f, odr-used whether or not
// a constructor uses it ([class.mem.general]/15); f is not defined (/12; S89)
int f();
struct S { int x = f(); };
int main() { return 0; }
