// expect: ill-formed
// [expr.new]/9, [over.match.list] (S64): with a bound evaluated at run time, the hypothetical element is copy-initialized
// from an empty initializer list, which selects the explicit default constructor
struct S { explicit S() {} S(int) {} };
int main() { int n = 2; S* p = new S[n]{1}; delete[] p; return 0; }
