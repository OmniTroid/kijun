// expect: ill-formed
// [dcl.fct.def.default]/2 (S91): the same, the move constructor never used
struct S { int v = 1; S() {} S(const S&&) = default; };
int main() { return 0; }
