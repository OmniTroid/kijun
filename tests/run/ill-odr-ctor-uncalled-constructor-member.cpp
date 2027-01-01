// expect: ill-formed (no diagnostic required)
// [class.base.init]/9: the definition of S() default-initializes m by M(), odr-used ([basic.def.odr]/8) whether or not S()
// is called; M() is not defined (/12; S89; before, no diagnostic)
struct M { M(); };
struct S { M m; S() {} };
int main() { return 0; }
