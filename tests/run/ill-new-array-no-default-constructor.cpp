// expect: ill-formed
// [expr.new]/24, [dcl.init.general]/6.2 (S64): default-initialized elements of a class without a default constructor
struct S { S(int) {} };
int main() { S* p = new S[2]; delete[] p; return 0; }
