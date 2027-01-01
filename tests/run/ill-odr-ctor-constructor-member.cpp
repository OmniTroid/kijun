// expect: ill-formed
// [class.base.init]/9, [basic.def.odr]/8, /12: S() calls M(), which is not defined (S89; before, an internal error)
struct M { M(); };
struct S { M m; S() {} };
int main() { S s; return 0; }
