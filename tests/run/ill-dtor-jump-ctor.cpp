// expect: ill-formed
// [stmt.dcl]/2: a jump past a declaration whose initialization is not vacuous
struct S { int a; S() : a(1) {} }; int main() { switch (1) { case 0: S s; case 1: break; } return 0; }
