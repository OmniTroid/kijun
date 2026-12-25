// expect: ill-formed
// [basic.def.odr]/2: an inline static data member is defined in its class
struct S { inline static int n = 1; }; int S::n = 2; int main() { return S::n; }
