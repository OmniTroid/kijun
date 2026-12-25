// expect: ill-formed
// [basic.def.odr]/2: two definitions of a class
struct S { int a; }; struct S { int a; }; int main() { return 0; }
