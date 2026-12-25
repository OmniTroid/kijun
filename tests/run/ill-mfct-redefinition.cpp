// expect: ill-formed
// [basic.def.odr]/2: a member function defined twice
struct S { int f() { return 0; } }; int S::f() { return 1; } int main() { return 0; }
