// expect: ill-formed
// [basic.def.odr]/12: a static data member that is odr-used is defined (no diagnostic required)
struct S { static int n; }; int main() { return S::n; }
