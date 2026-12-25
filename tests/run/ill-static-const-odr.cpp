// expect: ill-formed
// [basic.def.odr]/5, /12: binding a reference odr-uses a const static data member, which then needs a definition
struct S { static const int k = 5; }; int main() { const int& r = S::k; return r; }
