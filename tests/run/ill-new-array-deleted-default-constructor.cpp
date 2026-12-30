// expect: ill-formed
// [expr.new]/24, [dcl.fct.def.delete]/2 (S64): the default constructor of the elements is deleted
struct S { S() = delete; };
int main() { int n = 2; S* p = new S[n]; delete[] p; return 0; }
