// expect: ill-formed
// [expr.new]/9 (S64): with a bound evaluated at run time the hypothetical element is copy-initialized from an empty
// initializer list, though the braced-init-list provides for as many elements as the bound has at run time
struct S { S(int) {} };
int main() { int n = 2; S* p = new S[n]{1, 2}; delete[] p; return 0; }
