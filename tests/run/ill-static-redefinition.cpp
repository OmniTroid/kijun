// expect: ill-formed
// [basic.def.odr]/2: a static data member is defined once
struct S { static int n; }; int S::n = 1; int S::n = 2; int main() { return S::n; }
