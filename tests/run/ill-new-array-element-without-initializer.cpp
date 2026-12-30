// expect: ill-formed
// [expr.new]/24, [dcl.init.aggr]/6.2 (S64): with a constant bound, an element the braced-init-list does not provide for is
// copy-initialized from an empty initializer list, which the class cannot be
struct S { S(int) {} };
int main() { S* p = new S[3]{1, 2}; delete[] p; return 0; }
