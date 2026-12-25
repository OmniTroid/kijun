// expect: ill-formed
// [dcl.fct.def.default]/1: only special member functions are defaulted
struct S { int f() = default; }; int main() { return 0; }
