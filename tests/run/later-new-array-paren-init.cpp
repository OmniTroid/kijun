// expect: not in the reference yet
// [expr.new]/24, [dcl.init.general]/15.5 (S64): an array initialized by a parenthesized expression-list (parenthesized
// aggregate initialization)
int main() { int* p = new int[2](1, 2); int v = p[1]; delete[] p; return v - 2; }
